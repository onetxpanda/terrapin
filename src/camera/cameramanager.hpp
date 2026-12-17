#ifndef _CAMERA_MANAGER_H_
#define _CAMERA_MANAGER_H_

#include <memory>
#include <string>

#include <QQuickItem>
#include <QStringList>

#if defined(TERRAPIN_HAS_LIBCAMERA)
Q_DECLARE_METATYPE(std::shared_ptr<libcamera::Camera>)
#endif

class CameraItem;

class CameraManager : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

public:
    Q_PROPERTY(QStringList availableCameras READ availableCameras NOTIFY availableCamerasChanged)
    Q_PROPERTY(int cameraCount READ cameraCount NOTIFY availableCamerasChanged)

    explicit CameraManager(QQuickItem *parent = nullptr);

    ~CameraManager();
    
    static void declareQML() {
#if defined(TERRAPIN_HAS_LIBCAMERA)
        qRegisterMetaType<std::shared_ptr<libcamera::Camera>>("std::shared_ptr<libcamera::Camera>");
#endif
        qmlRegisterType<CameraManager>("CameraManager", 1, 0, "CameraManager");
    }

    Q_INVOKABLE void run();

    QStringList availableCameras() const { return m_availableCameras; }
    int cameraCount() const { return m_availableCameras.size(); }

#if defined(TERRAPIN_HAS_LIBCAMERA)
    std::shared_ptr<libcamera::Camera> getCamera(int cameraIndex);
    std::shared_ptr<libcamera::Camera> getCamera(std::string id);
#endif

Q_SIGNALS:
    void ready();
    void availableCamerasChanged();
#if defined(TERRAPIN_HAS_LIBCAMERA)
    void added(std::shared_ptr<libcamera::Camera> camera);
    void removed(std::shared_ptr<libcamera::Camera> camera);
#endif

private:
#if defined(TERRAPIN_HAS_LIBCAMERA)
    std::unique_ptr<libcamera::CameraManager> m_cm;
#endif
    QStringList m_availableCameras;

#if defined(TERRAPIN_HAS_LIBCAMERA)
    void refreshAvailableCameras();

    // libcamera signal handlers.
    void cameraAdded(std::shared_ptr<libcamera::Camera> camera);
    void cameraRemoved(std::shared_ptr<libcamera::Camera> camera);
#endif
};

#endif // _CAMERA_MANAGER_H_
