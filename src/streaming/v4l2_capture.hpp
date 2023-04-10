/*
 * This class receives v4l2_buffer's coming from the "capture" (output) side of
 * the V4L2 m2m h264 encoder, copies the data to a QByteArray, and queues the
 * v4l2_buffer again so the encoder can reuse it.
 *
 * It then forwards the h264 data to any objects that have connected to the
 * h264Data() signal on this class. This ensures thread boundaries are
 * respected and allows for the video stream to be distributed to multiple
 * objects at the same time.
 * 
 * V4L2Capture::run() loops and blocks on the VIDIOC_DQBUF ioctl until a
 * v4l2_buffer is available, then uses the buffer index to determine which of
 * the MMAP'd buffer addresses in m_buffers to read the data from.
 * 
 * The run() slot is intended to be connected to QThread::started() to run it
 * in a separate thread, otherwise the loop will block the calling thread.
 */

#ifndef _V4L2CAPTURE_H_
#define _V4L2CAPTURE_H_

#include <vector>

#include <linux/videodev2.h>

#include <gst/gst.h>
#include <gst/app/gstappsrc.h>

#include <QObject>
#include <QThread>
#include <QTimer>

#include "util.hpp"

Q_DECLARE_METATYPE(struct timeval)

#define V4L2_CAPTURE_WATCHDOG_TIMEOUT_SEC 30

class V4L2Capture : public QObject {
    Q_OBJECT
    
public:
    struct MMAPBuffer {
        void* start = nullptr;
        int length;
    };

    explicit V4L2Capture();

    ~V4L2Capture();

    void setH264Encoder(int v4l2_h264_encoder);

    /*
     * RenderStream provides these during V4L2 initialization, they're just
     * a list of memory addresses where the h264 buffers have been MMAP'd into 
     * CPU address space.
     */
    void setMMAPBuffers(std::vector<MMAPBuffer> v4l2_capture_buffers);

    /* 
     * qDebug() << operator support
     */
    operator QString() const;

Q_SIGNALS:
    void h264DataReady(QByteArray data, struct timeval timestamp);
    void stop();

public Q_SLOTS:
    void loop();
    void handleStop();

private Q_SLOTS:
    void watchdog();

private:
    Q_DISABLE_COPY(V4L2Capture)

    QElapsedTimer* m_elapsed_timer;
    QTimer* m_watchdog;

    bool m_run = true;

    int m_v4l2_h264_encoder = -1;

    std::vector<MMAPBuffer> m_v4l2_capture_buffers;
};

#endif // _V4L2CAPTURE_H_
