#ifndef _CAMERA_MANAGER_H_
#define _CAMERA_MANAGER_H_

#include <QQuickItem>
#include <QStringList>

Q_DECLARE_METATYPE(std::shared_ptr<libcamera::Camera>)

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
        qRegisterMetaType<std::shared_ptr<libcamera::Camera>>("std::shared_ptr<libcamera::Camera>");
        qmlRegisterType<CameraManager>("CameraManager", 1, 0, "CameraManager");
    }

    Q_INVOKABLE void run();

    QStringList availableCameras() const { return m_availableCameras; }
    int cameraCount() const { return m_availableCameras.size(); }

    std::shared_ptr<libcamera::Camera> getCamera(int cameraIndex);
    std::shared_ptr<libcamera::Camera> getCamera(std::string id);

Q_SIGNALS:
    void ready();
    void availableCamerasChanged();
    void added(std::shared_ptr<libcamera::Camera> camera);
    void removed(std::shared_ptr<libcamera::Camera> camera);

private:
    std::unique_ptr<libcamera::CameraManager> m_cm;
    QStringList m_availableCameras;

    void refreshAvailableCameras();

    // libcamera signal handlers.
    void cameraAdded(std::shared_ptr<libcamera::Camera> camera);
    void cameraRemoved(std::shared_ptr<libcamera::Camera> camera);
};

#endif // _CAMERA_MANAGER_H_
