#include "v4l2_m2m_h264_encoder.hpp"

#include <algorithm>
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
    : VideoEncoder{nullptr},
      m_frame_width(width),
      m_frame_height(height),
      m_framerate(framerate),
      m_bitrate(bitrate)
{
    init();
}

bool V4l2m2mh264::isAvailable() {
    const std::string path = "/sys/class/video4linux/";
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        return false;
    }
    for (const auto &entry : std::filesystem::directory_iterator(path, ec)) {
        auto device_file = std::filesystem::path("/dev") / entry.path().filename();
        int fd = open(device_file.c_str(), O_RDWR | O_NONBLOCK);
        if (fd < 0) continue;
        struct v4l2_capability cap = {};
        if (ioctl(fd, VIDIOC_QUERYCAP, &cap) != -1 &&
            (cap.capabilities & V4L2_CAP_VIDEO_M2M_MPLANE) &&
            (cap.capabilities & V4L2_CAP_STREAMING)) {
            for (int i = 0;; ++i) {
                struct v4l2_fmtdesc desc = {};
                desc.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
                desc.index = i;
                if (ioctl(fd, VIDIOC_ENUM_FMT, &desc) == -1) break;
                if (desc.pixelformat == V4L2_PIX_FMT_H264) {
                    close(fd);
                    return true;
                }
            }
        }
        close(fd);
    }
    return false;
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

    for (int fd : m_dmabuf) {
        if (fd >= 0) {
            close(fd);
        }
    }
    m_dmabuf.clear();
    m_free_output_indices.clear();

    if (m_v4l2_h264_encoder >= 0) {
        close(m_v4l2_h264_encoder);
        m_v4l2_h264_encoder = -1;
    }
}

#pragma public

int V4l2m2mh264::get_encoder_fd()
{
    return m_v4l2_h264_encoder;
}

int V4l2m2mh264::get_plane_pitch()
{
    return m_plane_pitch;
}

int V4l2m2mh264::get_uv_offset()
{
    return m_uv_offset;
}

std::vector<MMAPBuffer> V4l2m2mh264::getMMAPBuffers()
{
    Q_ASSERT(m_v4l2_capture_buffers.size() > 0);
    return m_v4l2_capture_buffers;
}

bool V4l2m2mh264::try_get_render_buffer(DMABufBuffer &dmabuf_buffer)
{
    Q_ASSERT(m_v4l2_h264_encoder != -1);

    std::lock_guard<std::mutex> lock(m_output_mutex);

    while (true) {
        v4l2_buffer buf = {};
        v4l2_plane planes[VIDEO_MAX_PLANES] = {};
        buf.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.field = V4L2_FIELD_NONE;
        buf.length = 1;
        buf.m.planes = planes;

        int ret;
        do {
            ret = ioctl(m_v4l2_h264_encoder, VIDIOC_DQBUF, &buf);
        } while (ret == -1 && errno == EINTR);

        if (ret < 0) {
            if (errno == EAGAIN) {
                break;
            }
            qWarning(v4l2m2m) << "VIDIOC_DQBUF output failed:" << strerror(errno);
            break;
        }
        if (buf.index < m_dmabuf.size()) {
            m_free_output_indices.push_back(buf.index);
        }
    }

    if (m_free_output_indices.empty()) {
        return false;
    }

    uint32_t idx = m_free_output_indices.front();
    m_free_output_indices.pop_front();

    if (idx >= m_dmabuf.size() || m_dmabuf[idx] < 0) {
        return false;
    }

    dmabuf_buffer = DMABufBuffer{};
    dmabuf_buffer.buf.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    dmabuf_buffer.buf.memory = V4L2_MEMORY_MMAP;
    dmabuf_buffer.buf.field = V4L2_FIELD_NONE;
    dmabuf_buffer.buf.index = idx;
    dmabuf_buffer.buf.length = 1;
    dmabuf_buffer.planes[0].bytesused = static_cast<uint32_t>(m_plane_sizeimage);
    dmabuf_buffer.buf.m.planes = dmabuf_buffer.planes;

    dmabuf_buffer.fd = m_dmabuf[idx];
    dmabuf_buffer.index = static_cast<int>(idx);
    dmabuf_buffer.plane_pitch = m_plane_pitch;
    dmabuf_buffer.uv_offset = m_uv_offset;
    dmabuf_buffer.sizeimage = m_plane_sizeimage;
    dmabuf_buffer.offset = 0;
    dmabuf_buffer.force_keyframe = false;

    return true;
}

void V4l2m2mh264::return_unused_buffer(int index)
{
    if (index < 0) {
        return;
    }
    std::lock_guard<std::mutex> lock(m_output_mutex);
    if (static_cast<size_t>(index) < m_dmabuf.size()) {
        m_free_output_indices.push_back(static_cast<uint32_t>(index));
    }
}

void V4l2m2mh264::queue_render_buffer(DMABufBuffer &dmabuf_buffer)
{
    std::lock_guard<std::mutex> lock(m_output_mutex);

    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
    auto now = (uint64_t)(ts.tv_nsec / 1000) + (uint64_t)ts.tv_sec * 1000000;

    struct timeval tv;
    tv.tv_sec = now / 1000000;
    tv.tv_usec = now % 1000000;

    dmabuf_buffer.buf.timestamp = tv;
    dmabuf_buffer.buf.sequence = m_sequence++;

    if (dmabuf_buffer.force_keyframe) {
        struct v4l2_control ctrl = {};
        ctrl.id = V4L2_CID_MPEG_VIDEO_FORCE_KEY_FRAME;
        int ret = ioctl(m_v4l2_h264_encoder, VIDIOC_S_CTRL, &ctrl);
        if (ret == -1) {
            qWarning(v4l2m2m) << "force keyframe failed:" << strerror(errno);
        }
    }

    dmabuf_buffer.planes[0].bytesused = static_cast<uint32_t>(dmabuf_buffer.sizeimage);
    dmabuf_buffer.buf.m.planes = dmabuf_buffer.planes;

    int ret;
    do {
        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_QBUF, &dmabuf_buffer.buf);
    } while (ret == -1 && errno == EINTR);
    if (ret == -1) {
        if (dmabuf_buffer.index >= 0 && static_cast<size_t>(dmabuf_buffer.index) < m_dmabuf.size()) {
            m_free_output_indices.push_back(static_cast<uint32_t>(dmabuf_buffer.index));
        }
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
                
        int fd = open(device_file.c_str(), O_RDWR | O_NONBLOCK);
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

    const int gopFrames = std::max(1, m_framerate * 2); // 2-second GOP (YouTube Live recommended)
    set_framerate(m_framerate);
    set_i_period(gopFrames);
    set_gop_size(gopFrames);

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
    mp_output->pixelformat = V4L2_PIX_FMT_NV12;
    mp_output->num_planes = 1;
    mp_output->colorspace = V4L2_COLORSPACE_REC709;
    mp_output->ycbcr_enc = V4L2_YCBCR_ENC_709;
    mp_output->quantization = V4L2_QUANTIZATION_LIM_RANGE;

    ret = ioctl(m_v4l2_h264_encoder, VIDIOC_S_FMT, &output_format);
    if (ret == -1)
    {
        throw std::system_error(errno,
                                std::generic_category(),
                                "failed to set format");
    }

    m_plane_pitch = mp_output->plane_fmt[0].bytesperline;
    m_plane_sizeimage = mp_output->plane_fmt[0].sizeimage;
    int aligned_height = (m_plane_pitch > 0) ? (m_plane_sizeimage * 2) / (3 * m_plane_pitch) : m_frame_height;
    if (aligned_height < m_frame_height) {
        aligned_height = m_frame_height;
    }
    m_uv_offset = m_plane_pitch * aligned_height;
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

    m_v4l2_output_buffer_count = output_buf.count;
    m_dmabuf.assign(m_v4l2_output_buffer_count, -1);
    m_free_output_indices.clear();

    for (uint32_t i = 0; i < m_v4l2_output_buffer_count; i++)
    {
        struct v4l2_exportbuffer expbuf = {};
        expbuf.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
        expbuf.index = i;
        expbuf.plane = 0;
        expbuf.flags = O_CLOEXEC | O_RDWR;

        ret = ioctl(m_v4l2_h264_encoder, VIDIOC_EXPBUF, &expbuf);
        if (ret == -1)
        {
            throw std::system_error(errno,
                                    std::generic_category(),
                                    "dmabuf export failed");
        }

        m_dmabuf[i] = expbuf.fd;
        m_free_output_indices.push_back(i);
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
