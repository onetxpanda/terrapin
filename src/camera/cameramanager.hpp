#ifndef _CAMERA_MANAGER_H_
#define _CAMERA_MANAGER_H_

#include <QQuickItem>

class CameraItem;

class CameraManager : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

public:
    explicit CameraManager(QQuickItem *parent = nullptr);

    ~CameraManager();
    
    static void declareQML() {
        qmlRegisterType<CameraManager>("CameraManager", 1, 0, "CameraManager");
    }

    Q_INVOKABLE void run();

    std::shared_ptr<libcamera::Camera> getCamera(int cameraIndex);
    std::shared_ptr<libcamera::Camera> getCamera(std::string id);

Q_SIGNALS:
    void ready();
    void added(std::shared_ptr<libcamera::Camera> camera);
    void removed(std::shared_ptr<libcamera::Camera> camera);

private:
    std::unique_ptr<libcamera::CameraManager> m_cm;

    // libcamera signal handlers.
    void cameraAdded(std::shared_ptr<libcamera::Camera> camera);
    void cameraRemoved(std::shared_ptr<libcamera::Camera> camera);
};

#endif // _CAMERA_MANAGER_H_
