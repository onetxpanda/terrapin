#include "gst_stream_output.hpp"

#include <gst/app/gstappsrc.h>

#include <QCoreApplication>
#include <QRegularExpression>

#include "util.hpp"

Q_DECLARE_LOGGING_CATEGORY(gststreamoutput)
Q_LOGGING_CATEGORY(gststreamoutput, "gststreamoutput")

static const char* stringFromGstState(GstState state) {
    switch (state) {
        case GST_STATE_VOID_PENDING:
            return "pending";
        case GST_STATE_NULL:
            return "null";
        case GST_STATE_READY:
            return "ready";
        case GST_STATE_PAUSED:
            return "paused";
        case GST_STATE_PLAYING:
            return "playing";
        default:
            return "unknown";
    }
}

static GstBusSyncReply gst_bus_callback(GstBus *bus, GstMessage *msg, gpointer data)
{
    Q_UNUSED(bus);

    GstStreamOutput* that = static_cast<GstStreamOutput*>(data);

    auto t = GST_MESSAGE_TYPE(msg);

    switch (t) {
        case GST_MESSAGE_ERROR:
        {
            const char *src_name = (msg->src && GST_OBJECT_NAME(msg->src)) ? GST_OBJECT_NAME(msg->src) : "unknown";
            QString src(src_name);

        GError *err;
        gchar *debug;
        gst_message_parse_error(msg, &err, &debug);
        QString errMsg = err ? QString::fromUtf8(err->message) : QStringLiteral("unknown error");
        g_print("%s: %s\n", src_name, err ? err->message : "unknown error");
        if (err) g_error_free(err);
        if (debug) g_free(debug);
            
            /*
             * This ensures that if the RTMPSINK disconnects for whatever reason, such 
             * as a TCP connection drop, the pipeline will restart and keep going
             * instead of failing in ways that will be difficult to recover from and
             * which will affect the rest of the system, such as a memory leak inside
             * gstreamer (queue element parameters don't seem to help).
             */
            if (that->destination() == StreamDestination::RTMP || src == "rtmpsink") {
                Q_EMIT that->statusChanged(QStringLiteral("Error: ") + errMsg);
                if (that->beginRestart())
                {
                    qCritical(gststreamoutput) << "Restarting RTMP connection after error from" << src << ":" << errMsg;
                    Q_EMIT that->restart();
                }
            }

            if (src == "rtspclientsink")
            {
                if (that->beginRestart()) {
                    QMetaObject::invokeMethod(qApp, []() { QCoreApplication::exit(1); }, Qt::QueuedConnection);
                }
            }

            break;
        }
        case GST_MESSAGE_WARNING: {
            const char *src_name = (msg->src && GST_OBJECT_NAME(msg->src)) ? GST_OBJECT_NAME(msg->src) : "unknown";
            GError *err = nullptr;
            gchar *debug = nullptr;
            gst_message_parse_warning(msg, &err, &debug);
            qWarning(gststreamoutput) << "GStreamer warning from" << src_name << ":"
                                      << (err ? err->message : "unknown")
                                      << (debug ? debug : "");
            if (err) g_error_free(err);
            if (debug) g_free(debug);
            break;
        }
        case GST_MESSAGE_STATE_CHANGED: {
            GstState old_state, new_state, pending;             
            gst_message_parse_state_changed(msg, &old_state, &new_state, &pending);
            //qCritical(gststreamoutput) << "State changed from:" << stringFromGstState(old_state) << " to:" << stringFromGstState(new_state) << ", pending:" << stringFromGstState(pending);
            if (GST_MESSAGE_SRC(msg) == GST_OBJECT(that->pipeline()) && old_state == GST_STATE_PAUSED && new_state == GST_STATE_PLAYING)
            {
                that->endRestart();
                Q_EMIT that->keyframeRequested();
                Q_EMIT that->statusChanged(QStringLiteral("Live"));
            }
            break;
        }
        case GST_MESSAGE_HAVE_CONTEXT: {
            break;
        }
        case GST_MESSAGE_EOS: {
            if (that->destination() == StreamDestination::RTMP) {
                Q_EMIT that->statusChanged(QStringLiteral("Reconnecting"));
                if (that->beginRestart()) {
                    qWarning(gststreamoutput) << "RTMP pipeline received EOS; restarting connection";
                    Q_EMIT that->restart();
                }
            }
            break;
        }
        default: {
            break;
        }
    }
    gst_message_unref(msg);
    return GST_BUS_DROP;
}


GstStreamOutput::GstStreamOutput(StreamDestination destination, QString configKey, AudioType audioType): 
StreamOutput{destination}, m_configKey{configKey}, m_audioType{audioType} {}

GstStreamOutput::~GstStreamOutput() {
    handleStop();
    cleanupPipeline();
    if (m_restartTimer) {
        m_restartTimer->stop();
        delete m_restartTimer;
        m_restartTimer = nullptr;
    }
    delete m_settings;
    delete m_elapsed_timer;
    if (m_watchdog) {
        m_watchdog->stop();
        delete m_watchdog;
    }
}

void GstStreamOutput::run()
{
    QObject::connect(this, &GstStreamOutput::start, this, &GstStreamOutput::handleStart);
    QObject::connect(this, &GstStreamOutput::stop, this, &GstStreamOutput::handleStop);
    QObject::connect(this, &GstStreamOutput::restart, this, &GstStreamOutput::handleRestart);

    m_settings = new QSettings;

    m_elapsed_timer = new QElapsedTimer;
    m_elapsed_timer->start();

    m_watchdog = new QTimer;
    m_watchdog->setSingleShot(false);
    m_watchdog->start(1000);
    QObject::connect(m_watchdog, &QTimer::timeout, this, &GstStreamOutput::watchdog);

    createPipeline();

    Q_EMIT start();
}

void GstStreamOutput::createPipeline() {
    GError *error = nullptr;
    if (!gst_init_check(NULL, NULL, &error))
    {
        qCritical(gststreamoutput) << error->message;
        g_error_free(error);
        throw std::runtime_error("GstStreamOutput::GstStreamOutput(): gst_init_check() failed");
    }

    GstElement *sink;

    int cfgFps = m_settings->value(QStringLiteral("rtmp/outputFramerate"), 30).toInt();
    m_framerate = (cfgFps >= 10 && cfgFps <= 60) ? cfgFps : 30;
    m_nextPts = GST_CLOCK_TIME_NONE;

    QString render_pipeline;
    QTextStream render_s(&render_pipeline);

    render_s << "appsrc name=appsource ! ";
    render_s << "video/x-h264,stream-format=(string)byte-stream,alignment=(string)au,framerate=(fraction)"
             << m_framerate << "/1 ! ";
    render_s << "h264parse config-interval=-1 ! ";

    QString urlKey = QString("%1/%2").arg(m_configKey, "url");
    QString url = m_settings->value(urlKey).toString().trimmed();
    QString streamKey = m_settings->value(QString("%1/streamKey").arg(m_configKey)).toString().trimmed();

    if (url.isEmpty())
    {
        qCritical(gststreamoutput) << "Stream section" << m_configKey << " requires a url in:" << m_settings->fileName();
        Q_EMIT statusChanged(QStringLiteral("Error: No server URL"));
        return;
    }

    if (m_destination == StreamDestination::RTMP && !streamKey.isEmpty()) {
        if (!url.endsWith('/')) {
            url.append('/');
        }
        url.append(streamKey);
    }

    url.replace('\'', "");
    Q_EMIT statusChanged(QStringLiteral("Connecting"));

    render_s << "queue name=vqueue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000 ! ";

    switch (m_destination)
    {
    case StreamDestination::RTMP:
    {
        if (m_audioType == AudioType::OPUS)
        {
            throw std::runtime_error("GstStreamOutput::createPipeline(): flvmux does not support Opus audio");
        }
        else if (m_audioType == AudioType::AAC)
        {
            render_s << "mux. audiotestsrc is-live=true wave=silence ! ";
            render_s << "audio/x-raw,channels=2,rate=44100 ! ";
            render_s << "audioconvert ! audioresample ! ";
            render_s << "voaacenc bitrate=128000 ! ";
            render_s << "aacparse ! ";
        }
        render_s << "mux. flvmux streamable=true name=mux ! ";
        render_s << "queue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000 ! ";
        render_s << "rtmpsink name=rtmpsink location='" << url << " live=1' ";

        break;
    }
    case StreamDestination::UDPRTP:
    {
        QRegularExpression re("(?<host>[\\.\\-\\w]+):(?<port>[\\d]+)");

        QRegularExpressionMatch match = re.match(url);

        if (!match.hasMatch())
        {
            qCritical(gststreamoutput) << "Stream section" << m_configKey << "has invalid UDPRTP url:" << url;
            return;
        }

        QString host = match.captured("host");
        QString port = match.captured("port");

        render_s << "rtph264pay config-interval=1 ! ";
        render_s << "udpsink host=" << host << " port=" << port << " ";

        break;
    }
    default:
    {
        throw std::runtime_error("H264StreamOutput::H264StreamOutput(): no stream destination set");
    }
    }

    m_pipeline = gst_parse_launch(render_pipeline.toUtf8(), &error);
    if (error)
    {
        qCritical(gststreamoutput) << error->message;
        g_error_free(error);
        if (m_pipeline) {
            gst_object_unref(m_pipeline);
            m_pipeline = nullptr;
        }
        throw std::runtime_error("H264StreamOutput::H264StreamOutput(): failed to parse gstreamer pipeline");
    }

    /*
     * Attach a GstBus message callback to receive events
     */
    GstBus *m_bus = gst_pipeline_get_bus(GST_PIPELINE(m_pipeline));
    g_assert(m_bus);

    gst_bus_set_sync_handler(m_bus, gst_bus_callback, (gpointer)this, NULL);
    gst_object_unref(m_bus);

    m_appsrc = gst_bin_get_by_name(GST_BIN(m_pipeline), "appsource");
    g_assert(m_appsrc);

    m_rtmpsink = gst_bin_get_by_name(GST_BIN(m_pipeline), "rtmpsink");
    m_rtspclientsink = gst_bin_get_by_name(GST_BIN(m_pipeline), "rtspclientsink");

    g_object_set(G_OBJECT(m_appsrc),
                 "stream-type", (int)GST_APP_STREAM_TYPE_STREAM,
                 "format", GST_FORMAT_TIME,
                 "is-live", true,
                 "block", false,
                 "do-timestamp", false,
                 NULL);
}

void GstStreamOutput::watchdog()
{
    if (m_elapsed_timer->elapsed() >= STREAM_OUTPUT_WATCHDOG_TIMEOUT_SEC * 1000)
    {
        qCritical(gststreamoutput) << "no h264 data received within watchdog timeout";
        //system("reboot");
    }
}

void GstStreamOutput::handleStart()
{
    qDebug(gststreamoutput) << "starting gstreamer pipeline";
    if (!m_pipeline) {
        return;
    }
    m_nextPts = GST_CLOCK_TIME_NONE;
    Q_EMIT keyframeRequested();
    gst_element_set_state(m_pipeline, GST_STATE_PLAYING);
}

void GstStreamOutput::handleStop()
{
    qDebug(gststreamoutput) << "stopping gstreamer pipeline";
    if (m_restartTimer) {
        m_restartTimer->stop();
    }
    if (!m_pipeline) {
        return;
    }

    GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(m_pipeline));
    if (bus) {
        gst_bus_set_sync_handler(bus, NULL, NULL, NULL);
        gst_object_unref(bus);
    }

    gst_element_set_state(m_pipeline, GST_STATE_NULL);

    GstStateChangeReturn ret;
    GstState state;
    GstState pending;

    ret = gst_element_get_state(m_pipeline, &state, NULL, GST_CLOCK_TIME_NONE);
    if (ret == GST_STATE_CHANGE_FAILURE)
    {
        qDebug(gststreamoutput) << "Pipeline would not stop";
    }
    else
    {
        qDebug(gststreamoutput) << "Pipeline is now in NULL state";
    }
}

void GstStreamOutput::handleRestart()
{
    qDebug(gststreamoutput) << "restarting gstreamer pipeline";
    handleStop();
    cleanupPipeline();

    if (!m_restartTimer) {
        m_restartTimer = new QTimer(this);
        m_restartTimer->setSingleShot(true);
        QObject::connect(m_restartTimer, &QTimer::timeout, this, [this]() {
            try {
                createPipeline();
            } catch (std::exception &e) {
                qCritical(gststreamoutput) << "Failed to recreate pipeline on restart:" << e.what();
                Q_EMIT statusChanged(QStringLiteral("Error: Pipeline failed"));
                endRestart();
                return;
            }
            Q_EMIT start();
        });
    }
    m_restartTimer->start(5000);
}

void GstStreamOutput::cleanupPipeline()
{
    qDebug(gststreamoutput) << "cleaning up gstreamer pipeline resources";
    m_nextPts = GST_CLOCK_TIME_NONE;

    // Unref elements obtained from gst_bin_get_by_name()
    if (m_appsrc) {
        gst_object_unref(m_appsrc);
        m_appsrc = nullptr;
    }

    if (m_rtmpsink) {
        gst_object_unref(m_rtmpsink);
        m_rtmpsink = nullptr;
    }

    if (m_rtspclientsink) {
        gst_object_unref(m_rtspclientsink);
        m_rtspclientsink = nullptr;
    }

    // Unref the pipeline itself
    if (m_pipeline) {
        GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(m_pipeline));
        if (bus) {
            gst_bus_set_sync_handler(bus, NULL, NULL, NULL);
            gst_object_unref(bus);
        }
        gst_object_unref(m_pipeline);
        m_pipeline = nullptr;
    }
}

void GstStreamOutput::h264DataReceived(QByteArray data, struct timeval timestamp)
{
    m_elapsed_timer->start();

    if (!m_appsrc || !m_pipeline)
    {
        //qCritical(h264streamoutput) << "H264StreamOutput::h264DataReceived(): gstreamer pipeline not running, dropping buffer";
        return;
    }

    GstBuffer *buf = gst_buffer_new_allocate(NULL, data.size(), NULL);
    if (!buf)
    {
        throw std::runtime_error("H264StreamOutput::h264DataReceived(): failed to allocate GstBuffer in capture handler");
    }

    GstMapInfo map;
    gboolean success = gst_buffer_map(buf, &map, GST_MAP_WRITE);
    if (!success)
    {
        /*
         * Memory was allocated but could not be mapped. We will free it, even
         * though the process is likely to exit when the exception below is
         * thrown.
         */
        gst_buffer_unref(buf);
        throw std::runtime_error("H264StreamOutput::h264DataReceived(): failed to mmap GstBuffer in capture handler");
    }

    /*
     * Copy the h264 data into the mapped GstBuffer.
     *
     * The GstBuffer was allocated using data.size() so it should be the same size
     * as the QByteArray.
     */
    memcpy(map.data, data.constData(), data.size());

    gst_buffer_unmap(buf, &map);

    // Stamp smooth, strictly-monotonic PTS locked to the pipeline clock (matching audiotestsrc)
    // so wall-clock thread wake jitter is not baked into FLV timestamps sent to YouTube.
    const GstClockTime frameDur = GST_SECOND / static_cast<GstClockTime>(m_framerate > 0 ? m_framerate : 30);
    GstClock *clock = gst_element_get_clock(m_pipeline);
    GstClockTime baseTime = gst_element_get_base_time(m_pipeline);
    if (clock && GST_CLOCK_TIME_IS_VALID(baseTime)) {
        GstClockTime nowTime = gst_clock_get_time(clock);
        GstClockTime runningTime = (nowTime > baseTime) ? (nowTime - baseTime) : 0;
        if (!GST_CLOCK_TIME_IS_VALID(m_nextPts)) {
            m_nextPts = runningTime;
        } else {
            GstClockTime step = frameDur;
            if (m_nextPts > runningTime + 150 * GST_MSECOND) {
                step = (frameDur * 9) / 10;
            }
            m_nextPts += step;
            if (runningTime > m_nextPts + 150 * GST_MSECOND) {
                m_nextPts = runningTime;
            }
        }
        GST_BUFFER_PTS(buf) = m_nextPts;
        GST_BUFFER_DTS(buf) = m_nextPts;
        GST_BUFFER_DURATION(buf) = frameDur;
    } else {
        m_nextPts = GST_CLOCK_TIME_IS_VALID(m_nextPts) ? (m_nextPts + frameDur) : 0;
        GST_BUFFER_PTS(buf) = m_nextPts;
        GST_BUFFER_DTS(buf) = m_nextPts;
        GST_BUFFER_DURATION(buf) = frameDur;
    }
    if (clock) {
        gst_object_unref(clock);
    }

    int ret;

    ret = gst_app_src_push_buffer(GST_APP_SRC(m_appsrc), buf);
    if (ret != GST_FLOW_OK)
    {
        qWarning(gststreamoutput) << "H264StreamOutput::h264DataReceived(): failed to push buffer to appsrc:" << ret;
        return;
    }
}
