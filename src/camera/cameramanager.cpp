#include <iostream>

#include <sys/mman.h>

#include "cameramanager.hpp"

Q_DECLARE_LOGGING_CATEGORY(cameramanager)
Q_LOGGING_CATEGORY(cameramanager, "cameramanager")

CameraManager::CameraManager(QQuickItem *parent): QQuickItem(parent) {}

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
        m_cm->start();
        if (m_cm->cameras().empty()) {
            qDebug(cameramanager) << Q_FUNC_INFO << "no cameras found";
            return;
        }
        
        for (const auto camera : m_cm->cameras()) {
            std::string cameraId = camera->id();
            qDebug(cameramanager) << Q_FUNC_INFO << cameraId.c_str();
        }

        m_cm->cameraAdded.connect(this, &CameraManager::cameraAdded);
        m_cm->cameraRemoved.connect(this, &CameraManager::cameraRemoved);

    } catch (std::exception &e) {
        qDebug(cameramanager) << Q_FUNC_INFO << e.what();
    }

    Q_EMIT ready();
}

CameraManager::~CameraManager() {}

std::shared_ptr<libcamera::Camera> CameraManager::getCamera(int cameraIndex) {
    std::string cameraId = m_cm->cameras()[cameraIndex]->id();

    auto camera = m_cm->get(cameraId);
    if (camera->acquire() < 0) {
        throw std::runtime_error("failed to acquire camera");
    }
    return camera;
}

std::shared_ptr<libcamera::Camera> CameraManager::getCamera(std::string id) {
    auto camera = m_cm->get(id);
    if (camera->acquire() < 0) {
        throw std::runtime_error("failed to acquire camera");
    }
    return camera;
}

void CameraManager::cameraAdded(std::shared_ptr<libcamera::Camera> camera) {
    qDebug(cameramanager) << Q_FUNC_INFO;
    Q_EMIT cameraAdded(camera);
}

void CameraManager::cameraRemoved(std::shared_ptr<libcamera::Camera> camera) {
    qDebug(cameramanager) << Q_FUNC_INFO;
    Q_EMIT cameraRemoved(camera);
}
