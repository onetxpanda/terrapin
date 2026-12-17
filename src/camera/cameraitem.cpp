#include <iostream>

#include <sys/mman.h>

#include "cameraitem.hpp"

Q_DECLARE_LOGGING_CATEGORY(cameraitem)
Q_LOGGING_CATEGORY(cameraitem, "cameraitem")

#if defined(TERRAPIN_HAS_LIBCAMERA)

#include "libcameraglrendernode.hpp"

#include <EGL/egl.h>
#include <EGL/eglext.h>

// Added for V4L2 HDR, which is not directly supported in libcamera yet
#include <unistd.h>
#include <fcntl.h>
#include <linux/videodev2.h>
#include <sys/ioctl.h>
#include <linux/dma-buf.h>

/*
* Thermal
* Calibrate (0x8000): v4l2-ctl -d 1 -c zoom_absolute=32768
* Radiometric (0x8004): v4l2-ctl -d 1 -c zoom_absolute=32772
*
*
*/
//Rec709/Rec709/Rec601/Limited

static void getColorSpaceInfo(std::optional<libcamera::ColorSpace> const &cs, EGLint &encoding, EGLint &range) {
    encoding = EGL_ITU_REC601_EXT;
    range = EGL_YUV_NARROW_RANGE_EXT;

    if (!cs.has_value()) {
        return;
    }

    if (cs.value().primaries == libcamera::ColorSpace::Primaries::Rec709 &&
        cs.value().transferFunction == libcamera::ColorSpace::TransferFunction::Srgb &&
        cs.value().ycbcrEncoding == libcamera::ColorSpace::YcbcrEncoding::Rec601 &&
        cs.value().range == libcamera::ColorSpace::Range::Limited) {
        encoding = EGL_ITU_REC601_EXT;
        range = EGL_YUV_NARROW_RANGE_EXT;
    }
    else if (cs.value().primaries == libcamera::ColorSpace::Primaries::Rec709 &&
             cs.value().transferFunction == libcamera::ColorSpace::TransferFunction::Rec709 &&
             cs.value().ycbcrEncoding == libcamera::ColorSpace::YcbcrEncoding::Rec601 &&
             cs.value().range == libcamera::ColorSpace::Range::Limited)
    {
        encoding = EGL_ITU_REC601_EXT;
        range = EGL_YUV_NARROW_RANGE_EXT;
    }
    else if (cs == libcamera::ColorSpace::Srgb) {
        encoding = EGL_ITU_REC601_EXT;
        range = EGL_YUV_FULL_RANGE_EXT;
    }
    else if (cs == libcamera::ColorSpace::Sycc) {
        encoding = EGL_ITU_REC601_EXT;
        range = EGL_YUV_FULL_RANGE_EXT;
    } else if (cs == libcamera::ColorSpace::Smpte170m) {
        encoding = EGL_ITU_REC601_EXT;
        range = EGL_YUV_NARROW_RANGE_EXT;
    } else if (cs == libcamera::ColorSpace::Rec709) {
        encoding = EGL_ITU_REC709_EXT;
        range = EGL_YUV_NARROW_RANGE_EXT;
    } else if (cs == libcamera::ColorSpace::Rec2020) {
        encoding = EGL_ITU_REC2020_EXT;
        range = EGL_YUV_NARROW_RANGE_EXT;
    } else {
        qDebug(cameraitem) << Q_FUNC_INFO << "unexpected colour space: " << libcamera::ColorSpace::toString(cs).c_str();
    }
}

CameraItem::CameraItem(QQuickItem *parent): QQuickItem(parent), m_controls(libcamera::controls::controls) {
    qRegisterMetaType<libcamera::Request*>();

    m_watchdog.setSingleShot(false);
    m_watchdog.start(1000);
    QObject::connect(&m_watchdog, &QTimer::timeout, this, &CameraItem::watchdog);

    m_elapsedTimer.start();

    /*
     * Hide log messages from libcamera itself, except those from the error
     * and fatal logging level.
     */
    qputenv("LIBCAMERA_LOG_LEVELS", "*:3");

    setFlag(ItemHasContents);
    QObject::connect(this, &CameraItem::doUpdate, this, &CameraItem::handleUpdate, Qt::QueuedConnection);
    QObject::connect(this, &CameraItem::completedRequest, this, &CameraItem::handleCompletedRequest, Qt::QueuedConnection);
    #if defined(USE_CV_STREAM)
    QObject::connect(this, &CameraItem::newCvBuffer, &m_cvDetection, &CVDetection::handleCvBuffer, Qt::QueuedConnection);
    #endif
}

CameraItem::~CameraItem() {
    stop();

    m_frame_buffers.clear();
}

void CameraItem::watchdog() {
    if (m_elapsedTimer.elapsed() >= LIBCAMERA_WATCHDOG_TIMEOUT_SEC * 1000) {
        if (m_online) {
            qCritical(cameraitem) << Q_FUNC_INFO << "no camera frames received within watchdog timeout camera index" << m_camera_index;
            m_online = false;
            Q_EMIT onlineChanged();
        }
    }
}

void CameraItem::setCameraManager(CameraManager *cameraManager) {
    if (m_cameraManager == cameraManager) {
        return;
    }
    if (m_cameraManager) {
        QObject::disconnect(m_cameraManager, &CameraManager::ready, this, &CameraItem::run);
        QObject::disconnect(m_cameraManager, &CameraManager::added, this, &CameraItem::cameraAdded);
        QObject::disconnect(m_cameraManager, &CameraManager::removed, this, &CameraItem::cameraRemoved);
    }

    m_cameraManager = cameraManager;

    if (m_cameraManager) {
        QObject::connect(m_cameraManager, &CameraManager::ready, this, &CameraItem::run);
        QObject::connect(m_cameraManager, &CameraManager::added, this, &CameraItem::cameraAdded);
        QObject::connect(m_cameraManager, &CameraManager::removed, this, &CameraItem::cameraRemoved);
    }

    Q_EMIT cameraManagerChanged();
}

CameraManager* CameraItem::cameraManager() {
    return m_cameraManager;
}

void CameraItem::cameraAdded(std::shared_ptr<libcamera::Camera> camera) {
    if (camera && m_camera && camera->id() == m_camera->id()) {
        //qDebug(cameraitem) << Q_FUNC_INFO << "camera re-added!";
    }
}

void CameraItem::cameraRemoved(std::shared_ptr<libcamera::Camera> camera) {
    if (camera && m_camera && camera->id() == m_camera->id()) {
        //qDebug(cameraitem) << Q_FUNC_INFO << "camera removed!";
    }
}

void CameraItem::run() {
    if (!m_cameraManager) {
        qDebug(cameraitem) << Q_FUNC_INFO << "no camera manager available";
        return;
    }

    if (m_camera) {
        stop();
    }

    try {
        m_camera = m_cameraManager->getCamera(m_camera_index);

        /*
         * Set up 2 streams, both video roles, one will be lower resolution for CV/ML
         */
        m_configuration = m_camera->generateConfiguration({ 
            libcamera::StreamRole::VideoRecording,
            #if defined(USE_CV_STREAM)
            libcamera::StreamRole::VideoRecording
            #endif
        });

        /*
         * Setting camera resolution to a high value tends to improve final
         * rendering quality, even on a smaller screen. Some sensors may
         * support an even higher value but the OpenGL texture will still
         * need to be able to render it, so 1080p is a good compomise.
         */
        libcamera::StreamConfiguration &mainStreamConfig = m_configuration->at(0);
        mainStreamConfig.pixelFormat = libcamera::formats::YUYV;
        libcamera::Size mainStreamSize(LIBCAMERA_RESOLUTION_WIDTH, LIBCAMERA_RESOLUTION_HEIGHT);
        mainStreamConfig.size = mainStreamSize;
        mainStreamConfig.bufferCount = LIBCAMERA_BUFFER_COUNT;
        m_configuration->orientation = static_cast<libcamera::Orientation>(m_orientation);

        #if defined(USE_CV_STREAM)
        /*
         * CV stream 1/4 the size of the main stream. This assumes the resolution
         * is evenly divisible by 4.
         */
        libcamera::Size cvStreamSize(mainStreamSize.width / 4, mainStreamSize.height / 4);
        libcamera::StreamConfiguration &cvStreamConfig = m_configuration->at(1);
        cvStreamConfig.pixelFormat = libcamera::formats::YUV420;
        cvStreamConfig.size = cvStreamSize;
        cvStreamConfig.bufferCount = LIBCAMERA_BUFFER_COUNT;
        #endif

        auto status = m_configuration->validate();
        
        // In libcamera's UVC pipeline code, the buffer count is forced
        // to 4, but only in validate().
        mainStreamConfig.bufferCount = LIBCAMERA_BUFFER_COUNT;

        switch (status) {
            case libcamera::CameraConfiguration::Valid: {
                break;
            }
            case libcamera::CameraConfiguration::Adjusted: {
                qDebug(cameraitem) << Q_FUNC_INFO << "camera configuration adjusted";
                #if defined(USE_CV_STREAM)
                qDebug(cameraitem) << Q_FUNC_INFO << "cv stream configuration is: " << cvStreamConfig.toString().c_str();
                #endif
                break;
            }
            case libcamera::CameraConfiguration::Invalid: {
                throw std::runtime_error("stream configurations invalid");
            }
        }
        
        qDebug(cameraitem) << Q_FUNC_INFO << "main stream configuration is: " << mainStreamConfig.toString().c_str();

        int res = m_camera->configure(m_configuration.get());
        if (res < 0) {
            throw std::runtime_error("failed to configure camera");
        }

        QSizeF scaled(mainStreamSize.width, mainStreamSize.height);
        
        const QRectF itemRect(0, 0, width(), height());

        scaled.scale(itemRect.size(), Qt::AspectRatioMode::KeepAspectRatio);
        m_contentRect = QRectF(QPointF(), scaled);
        m_contentRect.moveCenter(itemRect.center());

        for (libcamera::StreamConfiguration &config : *m_configuration) {
            libcamera::Stream *stream = config.stream();

            std::vector<std::unique_ptr<libcamera::FrameBuffer>> fb;

            for (int i = 0; i < config.bufferCount; i++) {
                std::string name("terrapin" + std::to_string(i));
                libcamera::UniqueFD fd = m_allocator.alloc(name.c_str(), config.frameSize);

                if (!fd.isValid()) {
                    throw std::runtime_error("failed to allocate capture buffers for stream");
                }

                std::vector<libcamera::FrameBuffer::Plane> plane(1);
                plane[0].fd = libcamera::SharedFD(std::move(fd));
                plane[0].offset = 0;
                plane[0].length = config.frameSize;

                fb.push_back(std::make_unique<libcamera::FrameBuffer>(plane));
                void *memory = mmap(NULL, config.frameSize, PROT_READ | PROT_WRITE, MAP_SHARED, plane[0].fd.get(), 0);
                if (memory == MAP_FAILED) {
                    throw std::runtime_error("failed to mmap capture buffer");
                }
                m_mapped_buffers[fb.back().get()].push_back(std::span<uint8_t>(static_cast<uint8_t *>(memory), config.frameSize));
            }

            m_frame_buffers[stream] = std::move(fb);
        }

        /*
         * Idea and code for this comes from the Raspberry Pi rpicam-apps, it adds the buffer pairs
         * to a new Request and puts the Requests in a list so they can be queued in the camera once it starts.
         */
    	std::map<libcamera::Stream *, std::queue<libcamera::FrameBuffer *>> free_buffers;
        for (auto &kv : m_frame_buffers)
        {
            free_buffers[kv.first] = {};
            for (auto &b : kv.second) {
                free_buffers[kv.first].push(b.get());
            }
        }

        while (true) {
            for (libcamera::StreamConfiguration &config : *m_configuration) {
                libcamera::Stream *stream = config.stream();
                if (stream == m_configuration->at(0).stream()) {
                    if (free_buffers[stream].empty()) {
                        goto finish;
                    }
                    std::unique_ptr<libcamera::Request> request = m_camera->createRequest();
                    if (!request) {
                        throw std::runtime_error("failed to create request");
                    }
                    m_requests.push_back(std::move(request));
                }
                else if (free_buffers[stream].empty()) {
                    throw std::runtime_error("concurrent streams need matching numbers of buffers");
                }

                libcamera::FrameBuffer *buffer = free_buffers[stream].front();
                free_buffers[stream].pop();
                if (m_requests.back()->addBuffer(stream, buffer) < 0) {
                    throw std::runtime_error("failed to add buffer to request");
                }
            }
        }

finish:
        m_streams["mainStream"] = m_configuration->at(0).stream();

        #if defined(USE_CV_STREAM)
        m_streams["cvStream"] = m_configuration->at(1).stream();
        #endif
        
        m_camera->requestCompleted.connect(this, &CameraItem::requestComplete);

        if (m_camera->start(&m_controls) < 0) {
            throw std::runtime_error("failed to start camera");
        }

        for (std::unique_ptr<libcamera::Request> &request : m_requests) {
            if (m_camera->queueRequest(request.get()) < 0) {
                throw std::runtime_error("failed to queue libcamera request");
            }
        }

        m_online = true;
        Q_EMIT onlineChanged();

    } catch (std::exception &e) {
        qDebug(cameraitem) << Q_FUNC_INFO << e.what();
        stop();
    }
}

void CameraItem::stop() {
    /*
     * Unwind libcamera internal state carefully.
     * 
     * First the Camera instance is stopped to put it back in Configured state.
     * 
     * Then stop accepting request callbacks (may need to ensure they are
     * re-queued in the camera before this happens, which probably requires a
     * mutex).
     * 
     * Then clear the stored request list, free the buffers allocated for each
     * Stream, and delete the Allocator.
     * 
     * Finally release the Camera to put it back in the Available state.
     * 
     */
    if (m_camera) {
        if (m_camera->stop() < 0) {
            // todo: should the remaining steps below still be allowed to run if the camera was
            // not running or disconnected?
            qDebug(cameraitem) << Q_FUNC_INFO << "failed to stop camera";
        }
        
        m_camera->requestCompleted.disconnect(this, &CameraItem::requestComplete);

        m_current_request = nullptr;
        m_next_request = nullptr;
        m_requests.clear();
        m_streams.clear();
        m_configuration.reset();
        
        m_camera->release();

        m_camera.reset();

        m_frame_buffers.clear();
        m_buffer_generation++;
    }

    for (auto &kv : m_mapped_buffers) {
        for (auto &span : kv.second) {
            munmap(span.data(), span.size());
        }
    }
    m_mapped_buffers.clear();
}

void CameraItem::setHDR(bool enabled) {    
    m_settings.setValue(settingKey(CameraHDRKey), enabled);
    //qDebug() << Q_FUNC_INFO << enabled;

    m_controls.set(libcamera::controls::HdrMode, enabled ? libcamera::controls::HdrModeSingleExposure : libcamera::controls::HdrModeOff);
    Q_EMIT hdrChanged();
}

int CameraItem::hdr() const {    
    return m_settings.value(settingKey(CameraHDRKey), LIBCAMERA_DEFAULT_HDR).toBool();
}

void CameraItem::setFramerate(int framerate) {
    // clamp the input value to a reasonable range
    if (framerate < LIBCAMERA_MIN_FRAMERATE) {
        framerate = LIBCAMERA_MIN_FRAMERATE;
    }
    if (framerate > LIBCAMERA_MAX_FRAMERATE) {
        framerate = LIBCAMERA_MAX_FRAMERATE;
    }
    // value is in microseconds
    int64_t frame_time = 1e6 / framerate;
    //qDebug(cameraitem) << Q_FUNC_INFO << framerate << ", interval:" << frame_time;
    m_settings.setValue(settingKey(CameraFramerateKey), framerate);
    const int64_t frame_limits[2] = {frame_time, frame_time};
    m_controls.set(libcamera::controls::FrameDurationLimits, std::span<const int64_t, 2>(frame_limits));
    m_controls.set(libcamera::controls::ExposureTime, frame_time);
    //m_controls.set(libcamera::controls::AnalogueGain, 10);
    Q_EMIT framerateChanged();
}

int CameraItem::framerate() const {
    return m_settings.value(settingKey(CameraFramerateKey), LIBCAMERA_DEFAULT_FRAMERATE).toInt();
}

void CameraItem::setBrightness(float brightness) {
    //qDebug(cameraitem) << Q_FUNC_INFO << brightness;

    if (brightness < 0.0) {
        brightness = 0.0;
    }
    if (brightness > 1.0) {
        brightness = 1.0;
    }
    m_settings.setValue(settingKey(CameraBrightnessKey), brightness);
    m_controls.set(libcamera::controls::Brightness, brightness);
    Q_EMIT brightnessChanged();
}

float CameraItem::brightness() const {    
    return m_settings.value(settingKey(CameraBrightnessKey), LIBCAMERA_DEFAULT_BRIGHTNESS).toFloat();
}


void CameraItem::setLensPosition(float lensPosition) {
    if (lensPosition < 0.0) {
        lensPosition = 0.0;
    }

    if (lensPosition > 1.0) {
        lensPosition = 1.0;
    }

    m_settings.setValue(settingKey(CameraLensPositionKey), lensPosition);
    m_controls.set(libcamera::controls::LensPosition, lensPosition);
    Q_EMIT lensPositionChanged();
}

float CameraItem::lensPosition() const {
    return m_settings.value(settingKey(CameraLensPositionKey), 1.0).toFloat();
}

void CameraItem::setAEMode(CameraItem::ExposureMode mode) {
    //qDebug(cameraitem) << Q_FUNC_INFO << mode;

    auto _mode = static_cast<std::underlying_type<ExposureMode>::type>(mode);
    m_settings.setValue(settingKey(CameraAEModeKey), _mode);
    m_controls.set(libcamera::controls::AeExposureMode, _mode);
    Q_EMIT aemodeChanged();
}

CameraItem::ExposureMode CameraItem::aemode() const {    
    auto defaultMode = CameraItem::ExposureMode::Normal;
    auto stored = m_settings.value(settingKey(CameraAEModeKey), static_cast<std::underlying_type<ExposureMode>::type>(defaultMode)).toInt();
    return static_cast<CameraItem::ExposureMode>(stored);
}


void CameraItem::setAFMode(CameraItem::AutoFocusMode mode) {    
    //qDebug(cameraitem) << Q_FUNC_INFO << mode;

    auto _mode = static_cast<std::underlying_type<AutoFocusMode>::type>(mode);
    m_settings.setValue(settingKey(CameraAFModeKey), _mode);
    m_controls.set(libcamera::controls::AfMode, _mode);
    Q_EMIT afmodeChanged();
}

CameraItem::AutoFocusMode CameraItem::afmode() const {    
    auto defaultMode = CameraItem::AutoFocusMode::Continuous;
    auto stored = m_settings.value(settingKey(CameraAFModeKey), static_cast<std::underlying_type<AutoFocusMode>::type>(defaultMode)).toInt();
    return static_cast<CameraItem::AutoFocusMode>(stored);
}






void CameraItem::setOrientation(CameraItem::Orientation orientation) {    
    //qDebug(cameraitem) << Q_FUNC_INFO << orientation;
    m_orientation = orientation;

    auto _orientation = static_cast<int>(m_orientation);
    m_settings.setValue(settingKey(CameraOrientationKey), _orientation);
    Q_EMIT orientationChanged();
}

CameraItem::Orientation CameraItem::orientation() const {    
    auto defaultOrientation = CameraItem::Orientation::Rotate0;
    auto stored = m_settings.value(settingKey(CameraOrientationKey), static_cast<int>(defaultOrientation));
    return static_cast<CameraItem::Orientation>(stored.toInt());
}

libcamera::Stream* CameraItem::GetStream(std::string const &name) const {
    auto it = m_streams.find(name);
    if (it == m_streams.end()) {
        return nullptr;
    }
    return it->second;
}

std::vector<std::span<uint8_t>> CameraItem::Mmap(libcamera::FrameBuffer *buffer) const {
    auto item = m_mapped_buffers.find(buffer);
    if (item == m_mapped_buffers.end()) {
        return {};
    }
    return item->second;
}

QSGNode *CameraItem::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *updatePaintNodeData) {
    Q_UNUSED(updatePaintNodeData);

    //qDebug(cameraitem) << Q_FUNC_INFO << "camera index" << m_camera_index;

    QSGRendererInterface *ri = window()->rendererInterface();
    if (!ri) {
        qDebug(cameraitem) << Q_FUNC_INFO << "no renderer interface for camera " << m_camera_index;
        return nullptr;
    }

    switch (ri->graphicsApi()) {
        case QSGRendererInterface::OpenGL: {
            if (!oldNode) {
                oldNode = new LibcameraGLRenderNode(m_force_rotate);
            }
        
            LibcameraGLRenderNode *libcamera_gl_render_node = static_cast<LibcameraGLRenderNode*>(oldNode);
        
            libcamera_gl_render_node->sync(this, m_contentRect, m_buffer_generation);

            /*
             * Swap the request buffers, queue the previous buffer in libcamera
             * for re-use. This method is called with both the render thread
             * and the main thread blocked, and m_next_request is only ever
             * set from the main thread in handleCompletedRequest().
             *
             * If m_current_request exists, the scene graph is no longer using it
             * by the time this method is called again, however there is likely
             * no guarantee that the OpenGL driver is finished reading from the
             * buffer memory address, at least not without forcing the GL pipeline
             * to stall.
             * 
             * It should only take a few milliseconds to render each frame, so
             * this may be unnecesary, however the cost of holding on to a request
             * buffer for one extra frame interval is minimal.
             */
            if (m_next_request != nullptr) {
                if (m_current_request != nullptr) {
                    queueRequest(m_current_request);
                }
                m_current_request = m_next_request;
                m_next_request = nullptr;
            }

            if (m_current_request != nullptr) {                  
                auto requestMetadata = m_current_request->metadata();
                auto buffers = m_current_request->buffers();

                auto mainStream = GetStream("mainStream");

                #if defined(USE_CV_STREAM)
                auto cvStream = GetStream("cvStream");
                #endif

                if (!mainStream
                    #if defined(USE_CV_STREAM)
                    || !cvStream
                    #endif
                    ) {
                    qCritical(cameraitem) << Q_FUNC_INFO << "could not find stream(s)";
                    return libcamera_gl_render_node;
                }

                auto mainStreamBuffer = buffers[mainStream];
                #if defined(USE_CV_STREAM)
                auto cvStreamBuffer = buffers[cvStream];
                #endif

                if (!mainStreamBuffer
                    #if defined(USE_CV_STREAM)
                    || !cvStreamBuffer
                    #endif
                    ) {
                    qCritical(cameraitem) << Q_FUNC_INFO << "could not find buffer(s)";
                    return libcamera_gl_render_node;
                }

                auto mainStreamMetadata = mainStreamBuffer->metadata();
                auto mainStreamCfg = mainStream->configuration();

                #if defined(USE_CV_STREAM)
                auto cvStreamMetadata = cvStreamBuffer->metadata();
                auto cvStreamCfg = cvStream->configuration();
                #endif

                /* 
                 * Camera frame format is planar, but on the Pi all 3 planes are
                 * accessible from one fd (may not be true on other platforms).
                 */
                int mainStreamFd = mainStreamBuffer->planes()[0].fd.get();
                int mainStreamFdOffset = mainStreamBuffer->planes()[0].offset;
                int mainStreamFdLength = mainStreamBuffer->planes()[0].length;

                /*
                 * LibcameraGLRenderNode::newBuffer() takes a pointer to this object
                 * and stores a GL texture in the texture member. The pointer is
                 * only ever accessed or modified by the render thread, which is
                 * blocked while this method is called.
                 */
                CameraBuffer mainBuffer;
                mainBuffer.width = mainStreamCfg.size.width;
                mainBuffer.height = mainStreamCfg.size.height;
                mainBuffer.stride = mainStreamCfg.stride;
                mainBuffer.fd = mainStreamFd;
                mainBuffer.offset = mainStreamFdOffset;
                mainBuffer.length = mainStreamFdLength;

                mainBuffer.fourcc = mainStreamCfg.pixelFormat.fourcc();
                mainBuffer.modifier = mainStreamCfg.pixelFormat.modifier();

                if (mainStreamCfg.pixelFormat != libcamera::formats::YUV420 &&
                    mainStreamCfg.pixelFormat != libcamera::formats::YUYV) {
                    qCritical(cameraitem) << "CameraItem::updatePaintNode: unexpected pixel format:" << mainStreamCfg.pixelFormat.toString().c_str();
                    return libcamera_gl_render_node;
                }

                getColorSpaceInfo(mainStreamCfg.colorSpace, mainBuffer.encoding, mainBuffer.range);

                #if defined(USE_CV_STREAM)
                /*
                 * Access the CV stream frame memory from the ARM side, so the luminance
                 * plane data can be copied into a temporary buffer.
                 */
                std::span<uint8_t> buf = Mmap(cvStreamBuffer)[0];
                uint8_t *image = (uint8_t *)buf.data();

                QByteArray cvBuffer((const char*)image, (int)(cvStreamCfg.size.width * cvStreamCfg.size.height));

                /*
                 * Pass the CV frame buffer to any connected slots. This adds
                 * another small CPU copy of the data.
                 */
                Q_EMIT newCvBuffer(cvBuffer);
                #endif

                /*
                 * Calculate instantaneous framerate and forward it to any connected slots
                 */
                auto request_timestamp = m_current_request->metadata().get(libcamera::controls::SensorTimestamp);
                uint64_t timestamp = request_timestamp ? *request_timestamp : mainStreamMetadata.timestamp;
                if (timestamp != m_previous_render_timestamp) {
                    int fps = m_previous_render_timestamp != 0 ? (1e9 / (timestamp - m_previous_render_timestamp)) : 0;
                    m_previous_render_timestamp = timestamp;

                    //qDebug(cameraitem) << Q_FUNC_INFO << "camera index" << m_camera_index << "measured framerate:" << m_measured_render_framerate;

                    QMetaObject::invokeMethod(this, [this, fps]() {
                        m_measured_render_framerate = fps;
                        Q_EMIT measuredFramerateChanged();
                    }, Qt::QueuedConnection);
                }

                /*
                 * Update the current buffer in the render node and trigger a 
                 * redraw
                 */
                libcamera_gl_render_node->newBuffer(mainBuffer); 
                libcamera_gl_render_node->markDirty(QSGNode::DirtyMaterial);

                //qDebug(cameraitem) << Q_FUNC_INFO << "queued render node buffer for camera index" << m_camera_index;
            }

            break;
        }
        default: {
            break;
        }
    }

    if (!oldNode) {
        qWarning(cameraitem) << Q_FUNC_INFO << "QSGRendererInterface reports unknown graphics API:" << ri->graphicsApi();
    }

    //qDebug(cameraitem) << Q_FUNC_INFO << "done for camera index" << m_camera_index;

    return oldNode;
}


/*
 * Callback from the libcamera thread, do not block here only pass the Request
 * along to the main thread via signal.
 */
void CameraItem::requestComplete(libcamera::Request *request) {
    if (request->status() == libcamera::Request::RequestCancelled) {
        return;
    }

    //qDebug(cameraitem) << Q_FUNC_INFO << "camera index" << m_camera_index;

    Q_EMIT completedRequest(request);
}

void CameraItem::queueRequest(libcamera::Request *request) {
    if (!m_camera || !request) {
        return;
    }

    auto buffers = request->buffers();
    auto mainStream = GetStream("mainStream");
    auto mainStreamBuffer = buffers[mainStream];
    int mainStreamFd = mainStreamBuffer->planes()[0].fd.get();

    struct dma_buf_sync dma_sync {};
    dma_sync.flags = DMA_BUF_SYNC_END | DMA_BUF_SYNC_READ;

    int ret = ::ioctl(mainStreamFd, DMA_BUF_IOCTL_SYNC, &dma_sync);
    if (ret) {
        qCritical(cameraitem) << "failed to sync dma buf on queue request:" << strerror(errno);
        return;
    }

    request->reuse(libcamera::Request::ReuseFlag::ReuseBuffers);
    request->controls() = m_controls;

    if (m_camera->queueRequest(request) < 0) {
        qDebug(cameraitem) << Q_FUNC_INFO << "queue request failed for camera index" << m_camera_index;
    }
}

/* 
 * This slot receives the Request/frame from the method above where
 * completedRequest() signal is emitted.
 *
 * Because CameraItem has affinity to the main thread, this slot will be called
 * on the main thread. The only other spot where m_current_request is accessed
 * is updatePaintNode(), which is always called with the main thread blocked.
 */
void CameraItem::handleCompletedRequest(libcamera::Request *request) {    
    bool valid = false;
    for (const auto &r : m_requests) {
        if (r.get() == request) {
            valid = true;
            break;
        }
    }
    if (!m_camera || !valid) {
        return;
    }

    //qDebug(cameraitem) << Q_FUNC_INFO << "camera index" << m_camera_index << ", interval:" << m_elapsedTimer.elapsed();
    auto buffers = request->buffers();
    auto mainStream = GetStream("mainStream");
    auto mainStreamBuffer = buffers[mainStream];
    int mainStreamFd = mainStreamBuffer->planes()[0].fd.get();

    struct dma_buf_sync dma_sync {};
    dma_sync.flags = DMA_BUF_SYNC_START | DMA_BUF_SYNC_READ;

    int ret = ::ioctl(mainStreamFd, DMA_BUF_IOCTL_SYNC, &dma_sync);
    if (ret) {
        qCritical(cameraitem) << "failed to sync dma buf on request complete:" << strerror(errno);
        return;
    }

    if (m_elapsedTimer.elapsed() < 1) {
        queueRequest(request);
        m_elapsedTimer.start();
        return;
    }

    m_elapsedTimer.start();

    if (!m_online) {
        m_online = true;
        Q_EMIT onlineChanged();
    }

    if (m_next_request != nullptr) {
        queueRequest(m_next_request);
    }

    m_next_request = request;

    Q_EMIT doUpdate();
}

void CameraItem::handleUpdate() {
    update();
}

#else

CameraItem::CameraItem(QQuickItem *parent) : QQuickItem(parent) {}

CameraItem::~CameraItem() = default;

void CameraItem::setCameraManager(CameraManager *cameraManager) {
    if (m_cameraManager == cameraManager) {
        return;
    }
    m_cameraManager = cameraManager;
    Q_EMIT cameraManagerChanged();
}

CameraManager *CameraItem::cameraManager() {
    return m_cameraManager;
}

void CameraItem::run() {}

void CameraItem::stop() {}

QSGNode *CameraItem::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) {
    return oldNode;
}

void CameraItem::setHDR(bool enabled) {
    m_settings.setValue(settingKey(CameraHDRKey), enabled);
    Q_EMIT hdrChanged();
}

int CameraItem::hdr() const {
    return m_settings.value(settingKey(CameraHDRKey), LIBCAMERA_DEFAULT_HDR).toBool();
}

void CameraItem::setFramerate(int framerate) {
    if (framerate < LIBCAMERA_MIN_FRAMERATE) framerate = LIBCAMERA_MIN_FRAMERATE;
    if (framerate > LIBCAMERA_MAX_FRAMERATE) framerate = LIBCAMERA_MAX_FRAMERATE;
    m_settings.setValue(settingKey(CameraFramerateKey), framerate);
    Q_EMIT framerateChanged();
}

int CameraItem::framerate() const {
    return m_settings.value(settingKey(CameraFramerateKey), LIBCAMERA_DEFAULT_FRAMERATE).toInt();
}

void CameraItem::setBrightness(float brightness) {
    if (brightness < 0.0f) brightness = 0.0f;
    if (brightness > 1.0f) brightness = 1.0f;
    m_settings.setValue(settingKey(CameraBrightnessKey), brightness);
    Q_EMIT brightnessChanged();
}

float CameraItem::brightness() const {
    return m_settings.value(settingKey(CameraBrightnessKey), LIBCAMERA_DEFAULT_BRIGHTNESS).toFloat();
}

void CameraItem::setLensPosition(float lensPosition) {
    if (lensPosition < 0.0f) lensPosition = 0.0f;
    if (lensPosition > 1.0f) lensPosition = 1.0f;
    m_settings.setValue(settingKey(CameraLensPositionKey), lensPosition);
    Q_EMIT lensPositionChanged();
}

float CameraItem::lensPosition() const {
    return m_settings.value(settingKey(CameraLensPositionKey), 1.0).toFloat();
}

void CameraItem::setAEMode(CameraItem::ExposureMode mode) {
    auto _mode = static_cast<std::underlying_type<ExposureMode>::type>(mode);
    m_settings.setValue(settingKey(CameraAEModeKey), _mode);
    Q_EMIT aemodeChanged();
}

CameraItem::ExposureMode CameraItem::aemode() const {
    auto defaultMode = CameraItem::ExposureMode::Normal;
    auto stored = m_settings.value(settingKey(CameraAEModeKey),
        static_cast<std::underlying_type<ExposureMode>::type>(defaultMode)).toInt();
    return static_cast<CameraItem::ExposureMode>(stored);
}

void CameraItem::setAFMode(CameraItem::AutoFocusMode mode) {
    auto _mode = static_cast<std::underlying_type<AutoFocusMode>::type>(mode);
    m_settings.setValue(settingKey(CameraAFModeKey), _mode);
    Q_EMIT afmodeChanged();
}

CameraItem::AutoFocusMode CameraItem::afmode() const {
    auto defaultMode = CameraItem::AutoFocusMode::Continuous;
    auto stored = m_settings.value(settingKey(CameraAFModeKey),
        static_cast<std::underlying_type<AutoFocusMode>::type>(defaultMode)).toInt();
    return static_cast<CameraItem::AutoFocusMode>(stored);
}

void CameraItem::setOrientation(CameraItem::Orientation orientation) {
    m_orientation = orientation;
    m_settings.setValue(settingKey(CameraOrientationKey), static_cast<int>(m_orientation));
    Q_EMIT orientationChanged();
}

CameraItem::Orientation CameraItem::orientation() const {
    auto defaultOrientation = CameraItem::Orientation::Rotate0;
    auto stored = m_settings.value(settingKey(CameraOrientationKey), static_cast<int>(defaultOrientation));
    return static_cast<CameraItem::Orientation>(stored.toInt());
}

#endif
