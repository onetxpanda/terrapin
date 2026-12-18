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

#ifndef _GSTSTREAMOUTPUT_H_
#define _GSTSTREAMOUTPUT_H_

#include <gst/gst.h>

#include "stream_output.hpp"

class GstStreamOutput : public StreamOutput {
    Q_OBJECT

public:
    explicit GstStreamOutput(StreamDestination destination, QString configKey, AudioType audioType);

    ~GstStreamOutput();

    // todo: this should not be exposed, it's here because a static callback from
    //       gstreamer needs access to it at the moment
    GstElement *m_rtmpsink= nullptr;
    GstElement *m_rtspclientsink= nullptr;
    GstElement *pipeline() const { return m_pipeline; }
    StreamDestination destination() const { return m_destination; }

    Q_INVOKABLE void setAudioType(AudioType audioType) { m_audioType = audioType; }

Q_SIGNALS:
    void statusChanged(const QString &status);
    void keyframeRequested();

public Q_SLOTS:
    /*
     * This slot expects the h264 buffers to be in byte-stream form with AU alignment
     */
    void h264DataReceived(QByteArray data, struct timeval timestamp) override;

    void run() override;

private Q_SLOTS:
    void watchdog() override;

    void handleStart() override;

    void handleStop() override;

    void handleRestart() override;

private:
    Q_DISABLE_COPY(GstStreamOutput)

    GstElement *m_pipeline = nullptr;
    GstElement *m_appsrc = nullptr;

    QTimer *m_restartTimer = nullptr;
    QString m_configKey;
    AudioType m_audioType;
    int m_framerate = 30;
    GstClockTime m_nextPts = GST_CLOCK_TIME_NONE;

    void createPipeline();
    void cleanupPipeline();
};

#endif // _GSTSTREAMOUTPUT_H_
