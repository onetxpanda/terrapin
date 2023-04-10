/*
 * This class receives h264 encoded data from V4L2Capture and passes it along
 * to a GStreamer pipeline via appsrc.
 * 
 * It is the last step in this graph:
 *  
 * rendering->encoding->transmission
 * 
 * The first and second elements are closely related and are implemented in
 * RenderStream.cpp.
 * 
 * Once the h264DataReceived() slot is called, the data is fed into a GStreamer
 * appsrc element and then streamed as RTP h264 to an IP, and to a Youtube Live
 * endpoint with RTMP.
 * 
 * To enable the Youtube Live stream, place a Youtube Live key linked to the
 * channel in the settings file at /var/lib/terrapin/terrapin.conf. If the
 * file doesn't exist, run the program at least once, the settings rows
 * will be written to the file and then they can be edited.
 * 
 */

#ifndef _H264STREAMOUTPUT_H_
#define _H264STREAMOUTPUT_H_

#include <gst/gst.h>

#include <QObject>
#include <QThread>
#include <QSettings>
#include <QElapsedTimer>
#include <QTimer>

#define H264_STREAM_OUTPUT_WATCHDOG_TIMEOUT_SEC 30

class H264StreamOutput : public QObject {
    Q_OBJECT

public:
    enum class StreamDestination {
        None,
        RTMP,
        UDPRTP,        
    };

    explicit H264StreamOutput(StreamDestination destination);

    ~H264StreamOutput();

    QString destination();

    // todo: this should not be exposed, it's here because a static callback from
    //       gstreamer needs access to it at the moment
    GstElement *m_rtmpsink= nullptr;

Q_SIGNALS:
    void start();

    void stop();

    void restart();

public Q_SLOTS:
    /*
     * This slot expects the h264 buffers to be in byte-stream form with AU alignment
     */
    void h264DataReceived(QByteArray data, struct timeval timestamp);

    void run();

private Q_SLOTS:
    void watchdog();

    void handleStart();

    void handleStop();

    void handleRestart();

private:
    Q_DISABLE_COPY(H264StreamOutput)

    StreamDestination m_destination;

    QTimer *m_watchdog;

    QSettings *m_settings;

    GstElement *m_pipeline = nullptr;
    GstElement *m_appsrc = nullptr;

    bool m_run = true;

    QElapsedTimer *m_elapsed_timer;
};

#endif // _H264STREAMOUTPUT_H_
