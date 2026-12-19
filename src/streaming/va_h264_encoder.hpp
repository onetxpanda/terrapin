#ifndef _VA_H264_ENCODER_H_
#define _VA_H264_ENCODER_H_

#include <atomic>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

#include <gbm.h>
#include <gst/gst.h>
#include <gst/allocators/gstdmabuf.h>
#include <gst/app/gstappsink.h>
#include <gst/app/gstappsrc.h>

#include "video_encoder.hpp"

class VaH264Encoder : public VideoEncoder {
    Q_OBJECT

public:
    explicit VaH264Encoder(int width, int height, int framerate, int bitrate, const QString &preferredBackend = QString());
    ~VaH264Encoder() override;

    static bool isAvailable(const QString &preferredBackend = QString());

    bool try_get_render_buffer(DMABufBuffer &buffer) override;
    void return_unused_buffer(int index) override;
    void queue_render_buffer(DMABufBuffer &buffer) override;
    void set_bitrate(int bitrate) override;
    QString backendName() const override { return m_backendName; }
    bool zeroCopyInput() const override { return m_dmabuf_caps.load(); }

private:
    Q_DISABLE_COPY(VaH264Encoder)

    enum class InputCapsMode {
        DmabufDrm,
        DmabufNv12,
        RawNv12
    };

    struct Slot {
        gbm_bo *bo = nullptr;
        int fd = -1;
        int stride = 0;
        int uv_offset = 0;
        int sizeimage = 0;
    };

    struct ReleaseCookie {
        VaH264Encoder *self = nullptr;
        int index = -1;
    };

    static void onBufferReleased(gpointer data);
    static QString pickBackend(const QString &preferredBackend);
    static const char *capsModeName(InputCapsMode mode);

    void initGbmBuffers();
    bool buildPipelineFor(const QString &backend, InputCapsMode mode);
    void teardownPipelineLocked();
    bool rebuildWithFallbackMode();
    void initPipeline();
    void logNegotiatedCaps();
    void pullLoop();

    int m_width = 0;
    int m_height = 0;
    int m_framerate = 30;
    int m_bitrate = 4000000;
    QString m_backendName;

    int m_drm_fd = -1;
    gbm_device *m_gbm = nullptr;

    std::mutex m_slot_mutex;
    std::vector<Slot> m_slots;
    std::deque<int> m_free_indices;
    uint64_t m_frame_index = 0;

    std::mutex m_pipe_mutex;
    GstElement *m_pipeline = nullptr;
    GstElement *m_appsrc = nullptr;
    GstElement *m_vpost = nullptr;
    GstElement *m_enc = nullptr;
    GstElement *m_appsink = nullptr;
    GstAllocator *m_dmabuf_alloc = nullptr;

    InputCapsMode m_caps_mode = InputCapsMode::RawNv12;
    std::atomic<bool> m_dmabuf_caps{false};
    std::atomic<bool> m_first_encoded{false};
    std::atomic<bool> m_fallback_requested{false};
    std::atomic<bool> m_running{false};
    std::thread m_pull_thread;
};

#endif // _VA_H264_ENCODER_H_
