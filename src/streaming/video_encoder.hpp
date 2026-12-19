#ifndef _VIDEO_ENCODER_H_
#define _VIDEO_ENCODER_H_

#include <sys/time.h>

#include <QByteArray>
#include <QObject>
#include <QString>

#include "dmabuf_buffer.hpp"
#include "stream_output.hpp"

class VideoEncoder : public QObject {
    Q_OBJECT

public:
    explicit VideoEncoder(QObject *parent = nullptr) : QObject(parent) {}
    ~VideoEncoder() override = default;

    virtual bool try_get_render_buffer(DMABufBuffer &buffer) = 0;
    virtual void return_unused_buffer(int index) = 0;
    virtual void queue_render_buffer(DMABufBuffer &buffer) = 0;
    virtual void set_bitrate(int bitrate) = 0;
    virtual QString backendName() const = 0;
    virtual bool zeroCopyInput() const { return false; }

Q_SIGNALS:
    void h264DataReady(QByteArray data, struct timeval timestamp);
};

#endif // _VIDEO_ENCODER_H_
