#include "v4l2_m2m_h264_encoder.hpp"

#include <system_error>
#include <filesystem>

#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <linux/videodev2.h>

Q_DECLARE_LOGGING_CATEGORY(v4l2m2m)
Q_LOGGING_CATEGORY(v4l2m2m, "v4l2m2m")

V4l2m2mh264::V4l2m2mh264(int width,
                         int height,
                         int framerate,
                         int bitrate)
    : QObject{nullptr},
      m_frame_width(width),
      m_frame_height(height),
      m_framerate(framerate),
      m_bitrate(bitrate)
{
    init();
}

V4l2m2mh264::~V4l2m2mh264() {
    if (m_v4l2_h264_encoder >= 0) {
        enum v4l2_buf_type output_type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
        ioctl(m_v4l2_h264_encoder, VIDIOC_STREAMOFF, &output_type);
        enum v4l2_buf_type capture_type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
        ioctl(m_v4l2_h264_encoder, VIDIOC_STREAMOFF, &capture_type);
    }

    for (const auto &buf : m_v4l2_capture_buffers) {
        if (buf.start && buf.start != MAP_FAILED && buf.length > 0) {
            munmap(buf.start, buf.length);
        }
    }
    m_v4l2_capture_buffers.clear();

    for (size_t i = 0; i < m_offsets.size(); i++) {
        if (m_offsets[i] && m_offsets[i] != MAP_FAILED && i < m_offset_lengths.size() && m_offset_lengths[i] > 0) {
            munmap(m_offsets[i], m_offset_lengths[i]);
        }
    }
    m_offsets.clear();
    m_offset_lengths.clear();

    for (int fd : m_dmabuf) {
        if (fd >= 0) {
            close(fd);
        }
    }
    m_dmabuf.clear();

    if (m_v4l2_h264_encoder >= 0) {
        close(m_v4l2_h264_encoder);
        m_v4l2_h264_encoder = -1;
    }
}

#pragma public

#warning TODO: consider using friend here instead of exposing the FD
int V4l2m2mh264::get_encoder_fd()
{
    return m_v4l2_h264_encoder;
}

int V4l2m2mh264::get_plane_pitch()
{
    return m_plane_pitch;
}

std::vector<MMAPBuffer> V4l2m2mh264::getMMAPBuffers()
{
    Q_ASSERT(m_v4l2_capture_buffers.size() > 0);
    return m_v4l2_capture_buffers;
}

DMABufBuffer V4l2m2mh264::get_render_buffer()
{
    //qDebug(v4l2m2m) << "4l2m2mh264::get_render_buffer()";

    Q_ASSERT(m_v4l2_h264_encoder != -1);

    DMABufBuffer dmabuf_buffer;

    int ret;

    v4l2_buffer buf;
    memset(&buf, 0, sizeof(buf));

    buf.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    buf.memory = V4L2_MEMORY_MMAP;
    buf.field = V4L2_FIELD_NONE;
    buf.length = 1;

    // v4l2_buffer.m.planes is a pointer, we either need
    // to allocate from the heap here or ensure that whatever
    // it points to is valid at least as long as the pointer.
    buf.m.planes = dmabuf_buffer.planes;

    do {
        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_DQBUF, &buf);
    } while (ret == -1 && errno == EINTR);
    if (ret < 0)
    {
        throw std::runtime_error("get_render_buffer() dequeue failed");
    }

    buf.m.planes[0].bytesused = m_plane_pitch * m_frame_height;

    if (buf.index >= m_dmabuf.size() || m_dmabuf[buf.index] < 0)
    {
        throw std::runtime_error("get_render_buffer() invalid buffer index");
    }

    dmabuf_buffer.buf = buf;
    dmabuf_buffer.fd = m_dmabuf[buf.index];
    dmabuf_buffer.index = buf.index;
    dmabuf_buffer.plane_pitch = m_plane_pitch;
    dmabuf_buffer.offset = 0;
    dmabuf_buffer.force_keyframe = false;

    return dmabuf_buffer;
}

void V4l2m2mh264::queue_render_buffer(DMABufBuffer &dmabuf_buffer)
{
    //qDebug(v4l2m2m) << "4l2m2mh264::queue_render_buffer()";

    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
    auto now = (uint64_t)(ts.tv_nsec / 1000) + (uint64_t)ts.tv_sec * 1000000;

    struct timeval tv;
    tv.tv_sec = now / 1000000;
    tv.tv_usec = now % 1000000;

    dmabuf_buffer.buf.timestamp = tv;
    dmabuf_buffer.buf.sequence = m_sequence;

    m_sequence++;

    if (dmabuf_buffer.force_keyframe) {

        struct v4l2_control ctrl;
        memset(&ctrl, 0, sizeof(ctrl));
        ctrl.id = V4L2_CID_MPEG_VIDEO_FORCE_KEY_FRAME;
        int ret = ioctl(m_v4l2_h264_encoder, VIDIOC_S_CTRL, &ctrl);
        if (ret == -1)
        {
            throw std::runtime_error("queue_render_buffer() force keyframe failed: " + std::to_string(errno));
        }
    }

    dmabuf_buffer.buf.m.planes = dmabuf_buffer.planes;

    int ret;
    do {
        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_QBUF, &dmabuf_buffer.buf);
    } while (ret == -1 && errno == EINTR);
    if (ret == -1)
    {
        throw std::runtime_error("queue_render_buffer() queue failed: " + std::to_string(errno));
    }
}

#pragma private

/*
 * Find, open, and return a matching m2m device if available on the system.
 *
 * V4L2 port names are reversed from the conventional usage, for historical reasons.
 *
 * To find an m2m h264 encoder:
 *     type:   V4L2_BUF_TYPE_VIDEO_CAPTURE
 *     fourcc: V4L2_PIX_FMT_H264
 * 
 * For an m2m h264 decoder:
 *     type:   V4L2_BUF_TYPE_VIDEO_OUTPUT
 *     fourcc: V4L2_PIX_FMT_H264
 * 
 */
int V4l2m2mh264::find_m2m_device()
{
    int ret;

    const std::string path = "/sys/class/video4linux/";

    for (const auto & entry : std::filesystem::directory_iterator(path))
    {
        auto device_file = std::filesystem::path("/dev") / entry.path().filename();
                
        int fd = open(device_file.c_str(), O_RDWR);
        if (fd < 0)
        {
            continue;
        }

        struct v4l2_capability cap = {};

        ret = ioctl(fd, VIDIOC_QUERYCAP, &cap);
        if (ret == -1)
        {
            close(fd);
            continue;
        }

        if (!((cap.capabilities & (V4L2_CAP_VIDEO_M2M_MPLANE)) && 
              (cap.capabilities & (V4L2_CAP_STREAMING))))
        {
            close(fd);
            continue;
        }

        for (int i = 0;; ++i)
        {
            struct v4l2_fmtdesc format_desc;
            
            memset(&format_desc, 0, sizeof(format_desc));

            format_desc.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
            format_desc.index = i;
            
            ret = ioctl(fd, VIDIOC_ENUM_FMT, &format_desc);
            if (ret == -1)
            {
                break;
            }

            if (format_desc.pixelformat == V4L2_PIX_FMT_H264)
            {
                return fd;
            }
        }

        close(fd);
    }

    return -1;
}

void V4l2m2mh264::init()
{
    //qDebug(v4l2m2m) << "4l2m2mh264::init()";

    int ret;

    m_v4l2_h264_encoder = find_m2m_device();
    if (m_v4l2_h264_encoder < 0)
    {
        throw std::runtime_error("h264 m2m encoder not found");
    }

    init_output_format();
    init_capture_format();
    init_output_buffers();
    init_capture_buffers();

    set_framerate(m_framerate);
    set_i_period(m_framerate);
    set_gop_size(m_framerate);

    set_bitrate(m_bitrate);

    set_repeat_seq_header(true);
    set_header_mode(V4L2_MPEG_VIDEO_HEADER_MODE_JOINED_WITH_1ST_FRAME);
    set_profile(V4L2_MPEG_VIDEO_H264_PROFILE_HIGH);
    set_level(V4L2_MPEG_VIDEO_H264_LEVEL_4_2);
    set_min_qp(16);
    set_max_qp(32);

    int type;

    /*
     * Enable both ports on the encoder device
     */
    type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_STREAMON, &type);
    if (ret == -1)
    {
        throw std::system_error(errno,
                                std::generic_category(),
                                "start output stream failed");
    }

    type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_STREAMON, &type);
    if (ret == -1)
    {
        throw std::system_error(errno,
                                std::generic_category(),
                                "start capture stream failed");
    }
}

#pragma format handling

/* 
 * Set up V4L2 capture format (the output side of the encoder, according to historical V4L2 naming convention)
 *
 */
void V4l2m2mh264::init_capture_format()
{
    int ret;

    struct v4l2_format capture_format;
    memset(&capture_format, 0, sizeof(struct v4l2_format));

    capture_format.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_G_FMT, &capture_format);
    if (ret == -1)
    {
        throw std::system_error(errno,
                                std::generic_category(),
                                "failed to get format");
    }

    struct v4l2_pix_format_mplane *mp_capture = &capture_format.fmt.pix_mp;
    mp_capture->width = m_frame_width;
    mp_capture->height = m_frame_height;
    mp_capture->num_planes = 1;
    mp_capture->field = V4L2_FIELD_ANY;
    mp_capture->colorspace = V4L2_COLORSPACE_DEFAULT;
    /*
     * Provide a fairly large capture (h264 encoded output) buffer to account for
     * variable bitrate with large (1080p) frame sizes
     */
    mp_capture->plane_fmt[0].sizeimage = m_output_buffer_size;
    mp_capture->pixelformat = V4L2_PIX_FMT_H264;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_S_FMT, &capture_format);
    if (ret == -1)
    {
        throw std::system_error(errno,
                                std::generic_category(),
                                "failed to set format");
    }
}

/*
 * Set up V4L2 output format (the input side of the encoder, according to historical V4L2 naming convention)
 *
 */
void V4l2m2mh264::init_output_format()
{
    int ret;
    
    struct v4l2_format output_format;
    memset(&output_format, 0, sizeof(struct v4l2_format));
    output_format.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_G_FMT, &output_format);
    if (ret == -1)
    {
        throw std::system_error(errno,
                                std::generic_category(),
                                "failed to get format");
    }

    struct v4l2_pix_format_mplane *mp_output = &output_format.fmt.pix_mp;
    mp_output->width = m_frame_width;
    mp_output->height = m_frame_height;
    mp_output->pixelformat = V4L2_PIX_FMT_RGBA32;
    mp_output->num_planes = 1;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_S_FMT, &output_format);
    if (ret == -1)
    {
        throw std::system_error(errno,
                                std::generic_category(),
                                "failed to set format");
    }

    m_plane_pitch = mp_output->plane_fmt[0].bytesperline;
}

#pragma buffer handling

/* 
 * Ask the V4L2 driver to allocate buffers for the "capture" (h264) side of the
 * encoder.
 */
void V4l2m2mh264::init_capture_buffers()
{
    int ret;

    struct v4l2_requestbuffers capture_buf = {};
    capture_buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
    capture_buf.memory = V4L2_MEMORY_MMAP;
    capture_buf.count = m_v4l2_capture_buffer_count;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_REQBUFS, &capture_buf);
    if (ret == -1)
    {
        throw std::system_error(errno, 
                                std::generic_category(), 
                                "buffer request failed");
    }

    /* 
     * We asked for a specific number of "capture" buffers, but the driver may require more
     * or provide less.
     */
    m_v4l2_capture_buffer_count = capture_buf.count;

    /* 
     * MMAP the "capture" buffers allocated by the v4l2 driver, then queue all of them
     * in the driver for use.
     */
    for (uint32_t i = 0; i < m_v4l2_capture_buffer_count; i++)
    {
        /* 
         * The only thing the rest of the system actually needs is the buffer index,
         * the address where the mmap'd buffer starts in memory, and the length of the
         * buffer.
         */
        MMAPBuffer mmap_buf;
        struct v4l2_buffer buf;
        struct v4l2_plane planes[1] = {};

        memset(&buf, 0, sizeof(buf));
            
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;
        buf.length = 1;
        buf.m.planes = planes;

        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_QUERYBUF, &buf);
        if (ret == -1)
        {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "query failed");
        }

        mmap_buf.length = buf.m.planes[0].length;
        mmap_buf.start = mmap(NULL,
                               mmap_buf.length,
                               PROT_READ | PROT_WRITE,
                               MAP_SHARED,
                               m_v4l2_h264_encoder,
                               buf.m.planes[0].m.mem_offset);

        if (mmap_buf.start == MAP_FAILED)
        {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "MMAP failed");
        }
        
        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_QBUF, &buf);
        if (ret == -1)
        {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "init_capture_buffers() queue failed");
        }

        m_v4l2_capture_buffers.push_back(mmap_buf);
    }
}

/* 
 * Ask the V4L2 driver to allocate buffers for the "output" (raw) side of the
 * encoder.
 */
void V4l2m2mh264::init_output_buffers()
{
    int ret;

    struct v4l2_requestbuffers output_buf = {};
    output_buf.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    output_buf.memory = V4L2_MEMORY_MMAP;
    output_buf.count = m_v4l2_output_buffer_count;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_REQBUFS, &output_buf);
    if (ret == -1)
    {
        throw std::system_error(errno,
                                std::generic_category(),
                                "buffer request failed");
    }

    /* 
     * We asked for a specific number of "output" buffers, but the driver may require more
     * or provide less.
     */
    m_v4l2_output_buffer_count = output_buf.count;
    m_dmabuf.assign(m_v4l2_output_buffer_count, -1);
    m_offsets.assign(m_v4l2_output_buffer_count, nullptr);
    m_offset_lengths.assign(m_v4l2_output_buffer_count, 0);

    /* 
     * DMABuf export the "output" buffers allocated by the v4l2 driver.
     * 
     * It is also possible to import dmabufs from another driver, including OpenGL,
     * however that generally leads to the memory being in a tiled format and it is
     * not clear how to ensure that works correctly in V4L2, as there is no way to 
     * tell V4L2 that the dmabuf is in a tiled format.
     */
    for (uint32_t i = 0; i < m_v4l2_output_buffer_count; i++)
    {
        struct v4l2_buffer buf;
        struct v4l2_plane planes[1] = {};

        memset(&buf, 0, sizeof(buf));

        buf.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;

        /* 
         * For dmabuf export we request mmap buffers first and then export them afterward.
         *
         * There is another memory type, V4L2_MEMORY_DMABUF, but it is for dmabuf import
         * and intended to be used with the VIDIOC_QBUF ioctl
         */
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;
        buf.length = 1;
        buf.m.planes = planes;
        buf.field = V4L2_FIELD_NONE;

        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_QUERYBUF, &buf);
        if (ret == -1)
        {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "query failed");
        }

        m_offsets[buf.index] = mmap(NULL,
                                    buf.m.planes[0].length,
                                    PROT_READ | PROT_WRITE,
                                    MAP_SHARED,
                                    m_v4l2_h264_encoder,
                                    buf.m.planes[0].m.mem_offset);

        if (m_offsets[buf.index] == MAP_FAILED)
        {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "mmap failed");
        }
        m_offset_lengths[buf.index] = buf.m.planes[0].length;
        memset(m_offsets[buf.index], 0, buf.m.planes[0].length);

        struct v4l2_exportbuffer expbuf = {};
        memset(&expbuf, 0, sizeof(expbuf));

        expbuf.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
        expbuf.index = buf.index;
        expbuf.plane = 0;
        expbuf.flags = O_CLOEXEC | O_RDWR;

        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_EXPBUF, &expbuf);
        if (ret == -1)
        {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "dmabuf export failed");
        }

        m_dmabuf[buf.index] = expbuf.fd;

        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_QBUF, &buf);
        if (ret == -1)
        {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "init_output_buffers() queue failed");
        }
    }
}

#pragma code configuration

/*
 * Configure the framerate on v4l2 output port
 */
void V4l2m2mh264::set_framerate(int framerate)
{
    int ret;

    struct v4l2_streamparm stream;
    memset(&stream, 0, sizeof(struct v4l2_streamparm));
    stream.parm.output.timeperframe.numerator = 1;
    stream.parm.output.timeperframe.denominator = framerate;

    stream.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_S_PARM, &stream);
    if (ret == -1)
    {
        throw std::system_error(errno,
                                std::generic_category(),
                                "failed to set stream params");
    }
}

void V4l2m2mh264::set_repeat_seq_header(bool repeat)
{
    set_ctrl(V4L2_CID_MPEG_VIDEO_REPEAT_SEQ_HEADER, repeat ? 1 : 0);
}

void V4l2m2mh264::set_header_mode(int mode)
{
    set_ctrl(V4L2_CID_MPEG_VIDEO_HEADER_MODE, mode);
}

void V4l2m2mh264::set_profile(int profile)
{
    set_ctrl(V4L2_CID_MPEG_VIDEO_H264_PROFILE, profile);
}

void V4l2m2mh264::set_level(int level)
{
    set_ctrl(V4L2_CID_MPEG_VIDEO_H264_LEVEL, level);
}

void V4l2m2mh264::set_bitrate(int bitrate)
{
    set_ctrl(V4L2_CID_MPEG_VIDEO_BITRATE, bitrate);
}

void V4l2m2mh264::set_i_period(int period)
{
    set_ctrl(V4L2_CID_MPEG_VIDEO_H264_I_PERIOD, period);
}

void V4l2m2mh264::set_gop_size(int gop_size)
{
    set_ctrl(V4L2_CID_MPEG_VIDEO_GOP_SIZE, gop_size);
}

void V4l2m2mh264::set_min_qp(int min_qp)
{
    set_ctrl(V4L2_CID_MPEG_VIDEO_H264_MIN_QP, min_qp);
}

void V4l2m2mh264::set_max_qp(int max_qp)
{
    set_ctrl(V4L2_CID_MPEG_VIDEO_H264_MAX_QP, max_qp);
}

void V4l2m2mh264::set_ctrl(uint ctrl, int value)
{
    int ret;

    struct v4l2_control ctl = {}; 
    ctl.id = ctrl;
    ctl.value = value;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_S_CTRL, &ctl);

    if (ret == -1)
    {
        throw std::system_error(errno,
                                std::generic_category(),
                                "failed to set v4l2 ctl");
    }

    struct v4l2_control g_ctl = {};
    g_ctl.id = ctrl;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_G_CTRL, &g_ctl);

    if (ret == -1)
    {
        throw std::system_error(errno,
                                std::generic_category(),
                                "failed to get v4l2 ctl");
    }

    if (g_ctl.value != value)
    {
        qDebug(v4l2m2m) << "ctl did not match after setting <" << ctrl << ">: " << value;
    }
}
