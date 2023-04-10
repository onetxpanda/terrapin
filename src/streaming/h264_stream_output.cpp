#include "h264_stream_output.hpp"

#include <gst/app/gstappsrc.h>

#include <QRegularExpression>

#include "util.hpp"

Q_DECLARE_LOGGING_CATEGORY(h264streamoutput)
Q_LOGGING_CATEGORY(h264streamoutput, "h264streamoutput")

static GstBusSyncReply gst_bus_callback(GstBus *bus, GstMessage *msg, gpointer data) {
    Q_UNUSED(bus);

    H264StreamOutput* that = static_cast<H264StreamOutput*>(data);

    auto t = GST_MESSAGE_TYPE(msg);

    switch (t) {
        case GST_MESSAGE_ERROR: {
            QString src(GST_OBJECT_NAME(msg->src));

            GError *err;
            gchar *debug;
            gst_message_parse_error(msg, &err, &debug);
            //g_print("%s: %s\n", GST_OBJECT_NAME(msg->src), err->message);
            g_error_free(err);
            g_free(debug);
            
            /*
             * This ensures that if the RTMPSINK disconnects for whatever reason, such 
             * as a TCP connection drop, the pipeline will restart and keep going
             * instead of failing in ways that will be difficult to recover from and
             * which will affect the rest of the system, such as a memory leak inside
             * gstreamer (queue element parameters don't seem to help).
             */
            if (src == "rtmpsink") {
                //qCritical(h264streamoutput) << "Restarting RTMP connection";
                Q_ASSERT(that->m_rtmpsink);
                Q_EMIT that->restart();
            }

            break;
        }
        case GST_MESSAGE_STATE_CHANGED: {
            break;
        }
        case GST_MESSAGE_HAVE_CONTEXT: {
            break;
        }
        case GST_MESSAGE_EOS: {
            break;
        }
        default: {
            break;
        }
    }
    return GST_BUS_DROP;
}


H264StreamOutput::H264StreamOutput(StreamDestination destination): QObject{nullptr}, m_destination(destination) {}

H264StreamOutput::~H264StreamOutput() {}

void H264StreamOutput::run() {
    QObject::connect(this, &H264StreamOutput::start, this, &H264StreamOutput::handleStart);
    QObject::connect(this, &H264StreamOutput::stop, this, &H264StreamOutput::handleStop);
    QObject::connect(this, &H264StreamOutput::restart, this, &H264StreamOutput::handleRestart);

    m_settings = new QSettings;
    m_elapsed_timer = new QElapsedTimer;
    m_elapsed_timer->start();

    m_watchdog = new QTimer;
    m_watchdog->setSingleShot(false);
    m_watchdog->start(1000);
    QObject::connect(m_watchdog, &QTimer::timeout, this, &H264StreamOutput::watchdog);

    GError* error = nullptr;
    if (!gst_init_check(NULL, NULL, &error)) {
        qCritical(h264streamoutput) << error->message;
        g_error_free(error);
        throw std::runtime_error("H264StreamOutput::H264StreamOutput(): gst_init_check() failed");
    }

    QString render_pipeline;
    QTextStream render_s(&render_pipeline);

    render_s << "appsrc name=appsource ! ";
    render_s << "video/x-h264,stream-format=(string)byte-stream,alignment=(string)au ! ";
    render_s << "h264parse ! ";

    switch (m_destination) {
        case StreamDestination::RTMP: {
            QString rtmpURL = m_settings->value("rtmp/url").toString();
            QString rtmpKey = m_settings->value("rtmp/key").toString();

            if (rtmpKey.isEmpty()) {
                qCritical(h264streamoutput) << "RTMP stream requires a key, set key in:" << m_settings->fileName();
                return;
            }

            render_s << "queue name=yt-in max-size-buffers=1 leaky=downstream ! ";
            render_s << "mux. audiotestsrc wave=silence ! ";
            //render_s << "mux. alsasrc device=hw:2 ! ";
            render_s << "voaacenc bitrate=128000 ! ";
            render_s << "aacparse ! ";
            render_s << "mux. flvmux streamable=true name=mux ! ";
            render_s << "queue ! ";
            render_s << "rtmpsink name=rtmpsink location=" << rtmpURL << "/" << rtmpKey << " ";
            
            break;
        }
        case StreamDestination::UDPRTP: {
            QString rtpDestination = m_settings->value("rtp/destination").toString();

            if (rtpDestination.isEmpty()) {
                qCritical(h264streamoutput) << "RTP stream requires a destination, set URL in:" << m_settings->fileName();
                return;
            }

            QRegularExpression re("(?<host>[\\.\\w]+):(?<port>[\\d]+)");

            QRegularExpressionMatch match = re.match(rtpDestination);

            if (match.hasMatch()) {
                QString host = match.captured("host");
                QString port = match.captured("port");

                render_s << "queue name=rtp-in max-size-buffers=1 leaky=downstream ! ";
                render_s << "rtph264pay ! ";
                render_s << "udpsink host=" << host << " port=" << port << " ";
            }
            
            break;
        }
        default: {
            throw std::runtime_error("H264StreamOutput::H264StreamOutput(): no stream destination set");
        }
    }

    m_pipeline = gst_parse_launch(render_pipeline.toUtf8(), &error);
    if (error) {
        qCritical(h264streamoutput) << error->message;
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

    g_object_set(G_OBJECT(m_appsrc),
        "stream-type", (int)GST_APP_STREAM_TYPE_STREAM,
        "format", GST_FORMAT_TIME,
        "is-live", true,
        "block", false,
        "do-timestamp", true,
        NULL);

    Q_EMIT start();
}

void H264StreamOutput::watchdog() {    
    if (m_elapsed_timer->elapsed() >= H264_STREAM_OUTPUT_WATCHDOG_TIMEOUT_SEC * 1000) {
        qCritical(h264streamoutput) << "no h264 data received within watchdog timeout";
    }
}

void H264StreamOutput::handleStart() {
    gst_element_set_state(m_pipeline, GST_STATE_PLAYING);
}

void H264StreamOutput::handleStop() {
    gst_element_set_state(m_pipeline, GST_STATE_NULL);
}

void H264StreamOutput::handleRestart() {
    handleStop();
    handleStart();
}

QString H264StreamOutput::destination() { 
    QString _s;
    QTextStream __s(&_s);
    switch (m_destination) {
        case StreamDestination::RTMP: {
            __s << "StreamDestination::RTMP";
            break;
        }
        case StreamDestination::UDPRTP: {
            __s << "StreamDestination::UDPRTP";
            break;
        }
        default: {
            __s << "StreamDestination::None";
            break;
        }
    }
    return _s;
}  

void H264StreamOutput::h264DataReceived(QByteArray data, struct timeval timestamp) {
    m_elapsed_timer->start();

    if (!m_appsrc || !m_pipeline) {
        //qCritical(h264streamoutput) << "H264StreamOutput::h264DataReceived(): gstreamer pipeline not running, dropping buffer";
        return;
    }

    GstBuffer *buf = gst_buffer_new_allocate(NULL, data.size(), NULL);
    if (!buf) {
        throw std::runtime_error("H264StreamOutput::h264DataReceived(): failed to allocate GstBuffer in capture handler");
    }

    GstMapInfo map;
    gboolean success = gst_buffer_map(buf, &map, GST_MAP_WRITE);
    if (!success) {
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

    /*
     * Todo:
     *
     * Youtube Live RTMP endpoint fails to process the stream when these timestamps
     * are added to the buffer.
     *
     * GstBuffer says: "The timestamps and duration are measured in nanoseconds
     *                  (they are GstClockTime values)."
     *
     * Perhaps audio and video timestamps must match, but GStreamer would need to
     * do that by reordering buffers.
     */
    #if defined(_USE_RTMP_TIMESTAMPS)
    auto now = (uint64_t)(timestamp.tv_usec * 1000) + (uint64_t)timestamp.tv_sec * 1000000000;
    buf->dts = GST_CLOCK_TIME_NONE;
    buf->pts = now;
    #endif // _USE_RTMP_TIMESTAMPS

    int ret;

    ret = gst_app_src_push_buffer(GST_APP_SRC(m_appsrc), buf);
    if (ret != GST_FLOW_OK) {
        throw std::runtime_error("H264StreamOutput::h264DataReceived(): failed to push buffer to appsrc");
    }
}
