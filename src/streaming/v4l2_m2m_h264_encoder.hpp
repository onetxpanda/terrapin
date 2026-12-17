/*

 */

#ifndef _V4L2_M2M_H264_ENCODER_H_
#define _V4L2_M2M_H264_ENCODER_H_

#include <deque>
#include <mutex>
#include <vector>

#include <linux/videodev2.h>

#include <QObject>

#include "mmap_buffer.hpp"
#include "util.hpp"

#include "dmabuf_buffer.hpp"
#include "video_encoder.hpp"

class V4l2m2mh264 : public VideoEncoder {
    Q_OBJECT
    
public:
    explicit V4l2m2mh264(int width, int height, int framerate, int bitrate);

    ~V4l2m2mh264() override;

    static bool isAvailable();

    int get_encoder_fd();
    int get_plane_pitch();
    int get_uv_offset();

    bool try_get_render_buffer(DMABufBuffer &buffer) override;
    void return_unused_buffer(int index) override;
    void queue_render_buffer(DMABufBuffer &buffer) override;
    void set_bitrate(int bitrate) override;
    QString backendName() const override { return QStringLiteral("v4l2-m2m"); }

    /*
     * A list of memory addresses where the h264 output buffers have been MMAP'd into 
     * CPU address space.
     */
    std::vector<MMAPBuffer> getMMAPBuffers();

Q_SIGNALS:

public Q_SLOTS:


private Q_SLOTS:

private:
    Q_DISABLE_COPY(V4l2m2mh264)

    const int m_output_buffer_size = (1024 + 512) << 10;

    int m_v4l2_h264_encoder = -1;

    std::mutex m_output_mutex;
    std::vector<int> m_dmabuf;
    std::deque<uint32_t> m_free_output_indices;

    int m_frame_width = 0;
    int m_frame_height = 0;

    int32_t m_plane_pitch = 0;
    int32_t m_plane_sizeimage = 0;
    int32_t m_uv_offset = 0;

    uint64_t m_sequence = 0;

    uint8_t m_v4l2_output_buffer_count = 5;
    uint8_t m_v4l2_capture_buffer_count = 5;

    int m_framerate = 0;
    int m_bitrate = 0;

    std::vector<MMAPBuffer> m_v4l2_capture_buffers;

    int find_m2m_device();
    void init();
    void init_output_format();
    void init_capture_format();
    void init_output_buffers();
    void init_capture_buffers();

    void set_ctrl(uint ctrl, int value);
    void set_framerate(int framerate);

    void set_repeat_seq_header(bool repeat);
    void set_header_mode(int mode);
    void set_profile(int profile);
    void set_level(int level);
    void set_gop_size(int gop_size);
    void set_i_period(int period);
    void set_min_qp(int min_qp);
    void set_max_qp(int max_qp);
};

#endif // _V4L2_M2M_H264_ENCODER_H_
