#include <iostream>

#include <sys/mman.h>

#include "cameramanager.hpp"

Q_DECLARE_LOGGING_CATEGORY(cameramanager)
Q_LOGGING_CATEGORY(cameramanager, "cameramanager")

CameraManager::CameraManager(QQuickItem *parent): QQuickItem(parent) {}

#if defined(TERRAPIN_HAS_LIBCAMERA)

void CameraManager::run() {
    /*
     * Hide log messages from libcamera itself, except those from the error
     * and fatal logging level.
     */
    qputenv("LIBCAMERA_LOG_LEVELS", "*:4");
    qDebug(cameramanager) << Q_FUNC_INFO << "Searching for cameras";

    /*
     * Start libcamera background thread and look for cameras.
     * 
     * This constructor is called by the QML engine.
     */
    try {
        m_cm = std::make_unique<libcamera::CameraManager>();
        if (m_cm->start() < 0) {
            qCritical(cameramanager) << Q_FUNC_INFO << "failed to start libcamera manager";
            return;
        }

        m_cm->cameraAdded.connect(this, &CameraManager::cameraAdded);
        m_cm->cameraRemoved.connect(this, &CameraManager::cameraRemoved);

        refreshAvailableCameras();

        if (m_cm->cameras().empty()) {
            qDebug(cameramanager) << Q_FUNC_INFO << "no cameras found";
            Q_EMIT ready();
            return;
        }
        
        for (const auto camera : m_cm->cameras()) {
            std::string cameraId = camera->id();
            qDebug(cameramanager) << Q_FUNC_INFO << cameraId.c_str();
        }

    } catch (std::exception &e) {
        qDebug(cameramanager) << Q_FUNC_INFO << e.what();
    }

    Q_EMIT ready();
}

CameraManager::~CameraManager() {
    if (m_cm) {
        m_cm->cameraAdded.disconnect(this, &CameraManager::cameraAdded);
        m_cm->cameraRemoved.disconnect(this, &CameraManager::cameraRemoved);
        m_cm->stop();
    }
}

std::shared_ptr<libcamera::Camera> CameraManager::getCamera(int cameraIndex) {
    if (!m_cm || cameraIndex < 0 || static_cast<size_t>(cameraIndex) >= m_cm->cameras().size()) {
        throw std::runtime_error("failed to acquire camera");
    }
    auto camera = m_cm->cameras().at(cameraIndex);
    
    if (!camera || camera->acquire() < 0) {
        throw std::runtime_error("failed to acquire camera");
    }
    return camera;
}

std::shared_ptr<libcamera::Camera> CameraManager::getCamera(std::string id) {
    if (!m_cm) {
        throw std::runtime_error("failed to acquire camera");
    }
    auto camera = m_cm->get(id);
    if (!camera || camera->acquire() < 0) {
        throw std::runtime_error("failed to acquire camera");
    }
    return camera;
}

void CameraManager::refreshAvailableCameras() {
    QStringList list;
    if (m_cm) {
        for (const auto &camera : m_cm->cameras()) {
            if (camera) {
                list.append(QString::fromStdString(camera->id()));
            }
        }
    }
    if (m_availableCameras != list) {
        m_availableCameras = list;
        Q_EMIT availableCamerasChanged();
    }
}

void CameraManager::cameraAdded(std::shared_ptr<libcamera::Camera> camera) {
    //qDebug(cameramanager) << Q_FUNC_INFO;
    QMetaObject::invokeMethod(this, [this]() { refreshAvailableCameras(); }, Qt::QueuedConnection);
    Q_EMIT added(camera);
}

void CameraManager::cameraRemoved(std::shared_ptr<libcamera::Camera> camera) {
    //qDebug(cameramanager) << Q_FUNC_INFO;
    QMetaObject::invokeMethod(this, [this]() { refreshAvailableCameras(); }, Qt::QueuedConnection);
    Q_EMIT removed(camera);
}

#else

CameraManager::~CameraManager() = default;

void CameraManager::run() {
    qInfo(cameramanager) << Q_FUNC_INFO << "libcamera support disabled in this build";
    Q_EMIT ready();
}

#endif
