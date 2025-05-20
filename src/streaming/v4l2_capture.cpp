#include "mmap_buffer.hpp"
#include "v4l2_capture.hpp"

#include <system_error>

#include <sys/ioctl.h>

Q_DECLARE_LOGGING_CATEGORY(v4l2capture)
Q_LOGGING_CATEGORY(v4l2capture, "v4l2capture")

V4L2Capture::V4L2Capture(): QObject{nullptr}
{
    qRegisterMetaType<struct timeval>();
}

V4L2Capture::~V4L2Capture() {}

void V4L2Capture::watchdog()
{
    if (m_elapsed_timer->elapsed() >= V4L2_CAPTURE_WATCHDOG_TIMEOUT_SEC * 1000) {
        qCritical(v4l2capture) << Q_FUNC_INFO << "no v4l2 output received within watchdog timeout";
    }
}

void V4L2Capture::handleStop()
{
    QObject::disconnect(this, &V4L2Capture::stop, this, &V4L2Capture::handleStop);
    QObject::disconnect(m_watchdog, &QTimer::timeout, this, &V4L2Capture::watchdog);

    m_run = false;
}

void V4L2Capture::setH264Encoder(int v4l2_h264_encoder)
{
    m_v4l2_h264_encoder = v4l2_h264_encoder;
}

void V4L2Capture::setMMAPBuffers(std::vector<MMAPBuffer> v4l2_capture_buffers)
{
    m_v4l2_capture_buffers = v4l2_capture_buffers;
}

V4L2Capture::operator QString() const
{ 
    QString _s;
    QTextStream __s(&_s);
    __s << "V4L2Capture(";
    __s << this;
    __s << ", ";
    __s << "fd: ";
    __s << m_v4l2_h264_encoder;
    __s << ")";
    return _s;
}  

void V4L2Capture::loop()
{
    Q_ASSERT(m_v4l2_h264_encoder);

    m_elapsed_timer = new QElapsedTimer;
    m_elapsed_timer->start();

    m_watchdog = new QTimer;
    m_watchdog->setSingleShot(false);
    m_watchdog->start(1000);
    QObject::connect(m_watchdog, &QTimer::timeout, this, &V4L2Capture::watchdog);

    QObject::connect(this, &V4L2Capture::stop, this, &V4L2Capture::handleStop);

    m_run = true;

    /*
     * Reuse the same struct, the kernel will fill in the fields. We only need
     * the index field, the memory was already mmap'd when the encoder was
     * set up in RenderStream, and the mmap addresses are in m_v4l2_capture_buffers by index
     */
    struct v4l2_buffer _buf;
    struct v4l2_plane _planes[VIDEO_MAX_PLANES] = {};
    memset(&_buf, 0, sizeof(_buf));

    _buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
    _buf.memory = V4L2_MEMORY_MMAP;

    /*
     * Always length of one, the mplane version of this API uses this field
     * for the length of the m.planes array, and for h264 there is only going
     * to be 1 plane
     */
    _buf.length = 1;
    _buf.m.planes = _planes;
    _buf.field = V4L2_FIELD_NONE;

    while (true)
    {
        if (!m_run)
        {
            qDebug(v4l2capture) << "V4L2Capture::loop(): stopping";
            return;
        }

        if (ioctl(m_v4l2_h264_encoder, VIDIOC_DQBUF, &_buf) == -1)
        {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "V4L2Capture::loop(): dequeue failed");
        }
        
        auto mem_start = m_v4l2_capture_buffers[_buf.index].start;
        auto data_size = _buf.m.planes[0].bytesused;

        QByteArray data((const char*)mem_start, data_size);

        Q_EMIT h264DataReady(data, _buf.timestamp);

        /* 
         * Queue the buffer so the encoder can use it again
         */
        if (ioctl(m_v4l2_h264_encoder, VIDIOC_QBUF, &_buf) == -1)
        {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "V4L2Capture::loop(): queue failed");
        }
    }
}
