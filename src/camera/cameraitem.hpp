#ifndef _CAMERA_ITEM_H_
#define _CAMERA_ITEM_H_

#include <map>
#include <queue>
#include <span>
#include <string>
#include <optional>

#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QThread>
#include <QTimer>
#include <QQueue>
#include <QImage>

#include <QElapsedTimer>

#if defined(TERRAPIN_HAS_LIBCAMERA)
#include "dma_heaps.hpp"
#endif

#define LIBCAMERA_BUFFER_COUNT 6
#define LIBCAMERA_RESOLUTION_WIDTH 1920
#define LIBCAMERA_RESOLUTION_HEIGHT 1080
#define LIBCAMERA_MIN_FRAMERATE 1
#define LIBCAMERA_MAX_FRAMERATE 60
#define LIBCAMERA_DEFAULT_FRAMERATE 30
#define LIBCAMERA_DEFAULT_BRIGHTNESS 0.5
#define LIBCAMERA_DEFAULT_HDR false

#define LIBCAMERA_WATCHDOG_TIMEOUT_SEC 30

#if defined(TERRAPIN_HAS_LIBCAMERA)
Q_DECLARE_METATYPE(libcamera::Request*)
Q_DECLARE_METATYPE(libcamera::controls::AeExposureModeEnum)
Q_DECLARE_METATYPE(libcamera::controls::AfModeEnum)
Q_DECLARE_METATYPE(libcamera::Orientation)
#endif

#include "camera_buffer.hpp"
#include "cameramanager.hpp"
//#include "cvdetection.hpp"

class CameraItem : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

public:
#if defined(TERRAPIN_HAS_LIBCAMERA)
    enum class ExposureMode {
#if (LIBCAMERA_VERSION_MAJOR > 0) || (LIBCAMERA_VERSION_MINOR >= 5)
        Normal = libcamera::controls::AeExposureModeEnum::AeExposureModeNormal,
        Short = libcamera::controls::AeExposureModeEnum::AeExposureModeShort,
        Long = libcamera::controls::AeExposureModeEnum::AeExposureModeLong,
        Custom = libcamera::controls::AeExposureModeEnum::AeExposureModeCustom
#else
        Normal = libcamera::controls::AeExposureModeEnum::ExposureNormal,
        Short = libcamera::controls::AeExposureModeEnum::ExposureShort,
        Long = libcamera::controls::AeExposureModeEnum::ExposureLong,
        Custom = libcamera::controls::AeExposureModeEnum::ExposureCustom
#endif
    };
#else
    enum class ExposureMode {
        Normal = 0,
        Short = 1,
        Long = 2,
        Custom = 3
    };
#endif

    Q_ENUM(ExposureMode)

#if defined(TERRAPIN_HAS_LIBCAMERA)
    enum class AutoFocusMode {
        Manual = libcamera::controls::AfModeEnum::AfModeManual,
        Auto = libcamera::controls::AfModeEnum::AfModeAuto,
        Continuous = libcamera::controls::AfModeEnum::AfModeContinuous
    };
#else
    enum class AutoFocusMode {
        Manual = 0,
        Auto = 1,
        Continuous = 2
    };
#endif

    Q_ENUM(AutoFocusMode)

#if defined(TERRAPIN_HAS_LIBCAMERA)
    enum class Orientation {
        Rotate0 = static_cast<int>(libcamera::Orientation::Rotate0),
        Rotate180 = static_cast<int>(libcamera::Orientation::Rotate180),
    };
#else
    enum class Orientation {
        Rotate0 = 1,
        Rotate180 = 3,
    };
#endif
    Q_ENUM(Orientation)

#if defined(TERRAPIN_HAS_LIBCAMERA)
    enum class NoiseReductionMode {
        Fast = libcamera::controls::draft::NoiseReductionModeEnum::NoiseReductionModeFast,
        HighQuality = libcamera::controls::draft::NoiseReductionModeEnum::NoiseReductionModeHighQuality
    };
#else
    enum class NoiseReductionMode {
        Fast = 1,
        HighQuality = 2
    };
#endif

    Q_ENUM(NoiseReductionMode)

    explicit CameraItem(QQuickItem *parent = nullptr);

    ~CameraItem();
    
    QSGNode *updatePaintNode(QSGNode *node, UpdatePaintNodeData *) override;

    static void declareQML() {
        qmlRegisterType<CameraItem>("CameraItem", 1, 0, "CameraItem");
#if defined(TERRAPIN_HAS_LIBCAMERA)
        qRegisterMetaType<libcamera::controls::AeExposureModeEnum>();
        qRegisterMetaType<libcamera::controls::AfModeEnum>();
        qRegisterMetaType<libcamera::Orientation>();
#endif
    }

    Q_PROPERTY(int measuredFramerate MEMBER m_measured_render_framerate NOTIFY measuredFramerateChanged)
    Q_PROPERTY(CameraManager *cameraManager WRITE setCameraManager READ cameraManager NOTIFY cameraManagerChanged)

    Q_PROPERTY(bool online MEMBER m_online NOTIFY onlineChanged)

    Q_PROPERTY(int cameraIndex MEMBER m_camera_index NOTIFY cameraIndexChanged)

    Q_PROPERTY(bool hdr WRITE setHDR READ hdr NOTIFY hdrChanged)

    Q_PROPERTY(bool forceRotate MEMBER m_force_rotate NOTIFY forceRotateChanged)

    Q_PROPERTY(int framerate WRITE setFramerate READ framerate NOTIFY framerateChanged)
    Q_PROPERTY(float brightness WRITE setBrightness READ brightness NOTIFY brightnessChanged)
    Q_PROPERTY(ExposureMode aemode WRITE setAEMode READ aemode NOTIFY aemodeChanged)
    Q_PROPERTY(AutoFocusMode afmode WRITE setAFMode READ afmode NOTIFY afmodeChanged)
    Q_PROPERTY(float lensPosition WRITE setLensPosition READ lensPosition NOTIFY lensPositionChanged)
    Q_PROPERTY(Orientation orientation WRITE setOrientation READ orientation NOTIFY orientationChanged)

    Q_INVOKABLE void run();
    Q_INVOKABLE void stop();

    void setHDR(bool enabled);
    int hdr() const;

    Q_INVOKABLE void setFramerate(int framerate);

    Q_INVOKABLE int framerate() const;

    Q_INVOKABLE void setBrightness(float brightness);

    Q_INVOKABLE float brightness() const;


    Q_INVOKABLE void setLensPosition(float lensPosition);

    Q_INVOKABLE float lensPosition() const;


    Q_INVOKABLE void setAEMode(ExposureMode mode);

    Q_INVOKABLE ExposureMode aemode() const;

    Q_INVOKABLE void setAFMode(AutoFocusMode mode);





    Q_INVOKABLE AutoFocusMode afmode() const;

    Q_INVOKABLE void setOrientation(Orientation orientation);

    Q_INVOKABLE Orientation orientation() const;

    Q_INVOKABLE void setCameraManager(CameraManager *cameraManager);

    Q_INVOKABLE CameraManager* cameraManager();

#if defined(TERRAPIN_HAS_LIBCAMERA)
    libcamera::Stream * GetStream(std::string const &name) const;

    std::vector<std::span<uint8_t>> Mmap(libcamera::FrameBuffer *buffer) const;
#endif

Q_SIGNALS:
#if defined(TERRAPIN_HAS_LIBCAMERA)
    void completedRequest(libcamera::Request *request);
#endif
    void doUpdate();

    #if defined(USE_CV_STREAM)
    void newCvBuffer(QByteArray cvBuffer);
    #endif

    void measuredFramerateChanged();

    void cameraIndexChanged();
    void cameraManagerChanged();

    void hdrChanged();

    void forceRotateChanged();

    void framerateChanged();
    void brightnessChanged();
    void aemodeChanged();
    void afmodeChanged();
    void orientationChanged();
    void onlineChanged();
    void lensPositionChanged();

public Q_SLOTS:
#if defined(TERRAPIN_HAS_LIBCAMERA)
    void handleCompletedRequest(libcamera::Request *request);
    void handleUpdate();
    
    // libcamera manager signal handlers.
    void cameraAdded(std::shared_ptr<libcamera::Camera> camera);
    void cameraRemoved(std::shared_ptr<libcamera::Camera> camera);
#endif
    
private Q_SLOTS:
#if defined(TERRAPIN_HAS_LIBCAMERA)
    void watchdog();
#endif

private:
    QElapsedTimer m_elapsedTimer;

    QTimer m_watchdog;
    
    QSettings m_settings;

#if defined (USE_CV_STREAM)
    CVDetection m_cvDetection;
#endif

#if defined(TERRAPIN_HAS_LIBCAMERA)
    libcamera::ControlList m_controls;

    std::shared_ptr<libcamera::Camera> m_camera;
    std::unique_ptr<libcamera::CameraConfiguration> m_configuration;

	std::map<libcamera::FrameBuffer *, std::vector<std::span<uint8_t>>> m_mapped_buffers;
	std::map<std::string, libcamera::Stream *> m_streams;
	std::map<libcamera::Stream *, std::vector<std::unique_ptr<libcamera::FrameBuffer>>> m_frame_buffers;

    libcamera::Request * m_current_request = nullptr;
    libcamera::Request * m_next_request = nullptr;
#endif

    uint64_t m_previous_render_timestamp = 0;

    int m_measured_render_framerate = 0;

    CameraManager *m_cameraManager = nullptr;

    bool m_online = false;

    int m_camera_index = 0;

    QSize m_nativeSize;
    QRectF m_contentRect;

    Qt::AspectRatioMode m_aspectRatioMode = Qt::KeepAspectRatio;

    Orientation m_orientation = Orientation::Rotate0;

    bool m_force_rotate = false;

#if defined(TERRAPIN_HAS_LIBCAMERA)
    DmaHeap m_allocator;
    std::vector<std::unique_ptr<libcamera::Request>> m_requests;

    void requestComplete(libcamera::Request *request);
    void queueRequest(libcamera::Request *request);
#endif
    QString settingKey(const char *key) const {
        return QString("%1_%2").arg(key).arg(m_camera_index);
    }
    
    // state for the rendernode
    uint64_t m_buffer_generation = 0;
};

Q_DECLARE_METATYPE(CameraItem::ExposureMode)
Q_DECLARE_METATYPE(CameraItem::AutoFocusMode)
Q_DECLARE_METATYPE(CameraItem::Orientation)
Q_DECLARE_METATYPE(CameraItem::NoiseReductionMode)

#endif // _CAMERA_ITEM_H_
