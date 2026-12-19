cmake_minimum_required(VERSION 3.16)

message("Generated with config types: ${CMAKE_CONFIGURATION_TYPES}")

set(CMAKE_AUTOMOC ON)
add_compile_definitions(QT_DISABLE_DEPRECATED_BEFORE=0x060000)

project(terrapin)

# prevent conflict with libcamera signals/slots
set(QT_NO_KEYWORDS ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_C_FLAGS_DEBUG "-g -DDEBUG")
set(CMAKE_CXX_FLAGS_DEBUG "-g -DDEBUG")

include(FindPkgConfig)
if(!${PKG_CONFIG_FOUND})
  MESSAGE(FATAL_ERROR "pkg-config required. Please install it")
  return("Error - pkg-config not found")
endif()

pkg_check_modules(GSTREAMER gstreamer-1.0>=1.26
                            gstreamer-video-1.0>=1.26
                            gstreamer-allocators-1.0>=1.26
                            gstreamer-app-1.0>=1.26 REQUIRED)

option(TERRAPIN_ENABLE_LIBCAMERA "Enable local libcamera support" ON)

pkg_check_modules(AVAHI avahi-client REQUIRED)
pkg_check_modules(GLESV2 glesv2 REQUIRED)
pkg_check_modules(GL gl REQUIRED)
pkg_check_modules(EGL egl REQUIRED)
pkg_check_modules(LIBDRM libdrm REQUIRED)
pkg_check_modules(GBM gbm REQUIRED)
if(TERRAPIN_ENABLE_LIBCAMERA)
  pkg_check_modules(LIBCAMERA REQUIRED IMPORTED_TARGET libcamera)
  add_compile_definitions(TERRAPIN_HAS_LIBCAMERA=1)
endif()
pkg_check_modules(DBUS dbus-1 REQUIRED)

find_package(Qt6 6.5 COMPONENTS Core Widgets Qml Quick Network Sql WebSockets OpenGL REQUIRED)

find_package(Threads REQUIRED)

set(SRC_LIST
    src/avahi.cpp
    src/avahi.hpp
    src/constants.cpp
    src/constants.hpp
    src/main.cpp
    src/util.cpp
    src/util.hpp
    src/platform/reterminal.cpp
    src/platform/reterminal.hpp
    src/platform/platform.cpp
    src/platform/platform.hpp
    src/sensors/homeassistant.hpp
    src/sensors/homeassistant.cpp
    src/sensors/sensortypes.hpp
    src/sensors/sensors.hpp
    src/sensors/sensors.cpp
    src/sensors/blebridge.hpp
    src/sensors/blebridge.cpp
    src/camera/cameraitem.hpp
    src/camera/cameraitem.cpp
    src/camera/gstcameraitem.hpp
    src/camera/gstcameraitem.cpp
    src/camera/cameramanager.hpp
    src/camera/cameramanager.cpp
    src/camera/cvdetection.hpp
    src/camera/cvdetection.cpp
    src/streaming/dmabuf_buffer.hpp
    src/streaming/mmap_buffer.hpp
    src/streaming/stream_destination.hpp
    src/streaming/stream_output.hpp
    src/streaming/stream_output.cpp
    src/streaming/go2rtc_client.hpp
    src/streaming/go2rtc_client.cpp
    src/streaming/maskmanager.hpp
    src/streaming/maskmanager.cpp
    src/streaming/gst_stream_output.hpp
    src/streaming/gst_stream_output.cpp
    src/streaming/ws_stream_output.hpp
    src/streaming/ws_stream_output.cpp
    src/streaming/v4l2_m2m_h264_encoder.hpp
    src/streaming/v4l2_m2m_h264_encoder.cpp
    src/streaming/video_encoder.hpp
    src/streaming/va_h264_encoder.hpp
    src/streaming/va_h264_encoder.cpp
    src/streaming/youtube_manager.hpp
    src/streaming/youtube_manager.cpp
    src/streaming/v4l2_capture.hpp
    src/streaming/v4l2_capture.cpp
    src/streaming/renderstream.hpp
    src/streaming/renderstream.cpp
    src/web/diagnostics_service.hpp
    src/web/diagnostics_service.cpp
    src/web/overlay_layout.hpp
    src/web/overlay_layout.cpp
    src/web/overlay_store.hpp
    src/web/overlay_store.cpp
    src/web/web.hpp
    src/web/web.cpp
    )

if(TERRAPIN_ENABLE_LIBCAMERA)
  list(APPEND SRC_LIST
      src/camera/dma_heaps.hpp
      src/camera/dma_heaps.cpp
      src/camera/libcameraglrendernode.hpp
      src/camera/libcameraglrendernode.cpp
      )
endif()

qt6_add_resources(RESOURCES terrapin.qrc)


add_executable(terrapin ${SRC_LIST} ${RESOURCES})
target_link_options(terrapin PRIVATE -rdynamic)

option(TERRAPIN_USE_PCH "Use GCC/Clang precompiled headers (disable for ccache builds)" ON)
if(TERRAPIN_USE_PCH)
  target_precompile_headers(terrapin PRIVATE ${CMAKE_SOURCE_DIR}/src/pch.hpp)
else()
  target_compile_options(terrapin PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-include;${CMAKE_SOURCE_DIR}/src/pch.hpp>")
endif()

#link_directories(${GSTREAMER_LIBRARY_DIRS})

target_include_directories(terrapin PRIVATE ${GSTREAMER_INCLUDE_DIRS})
if(TERRAPIN_ENABLE_LIBCAMERA)
  target_include_directories(terrapin PRIVATE ${LIBCAMERA_INCLUDE_DIRS})
endif()
target_include_directories(terrapin PRIVATE src)

target_link_libraries(terrapin 
    Threads::Threads
    ${DBUS_LIBRARIES}
    ${CMAKE_DL_LIBS}
    ${AVAHI_LIBRARIES}
    $<$<BOOL:${TERRAPIN_ENABLE_LIBCAMERA}>:${LIBCAMERA_LIBRARIES}>
    ${GSTREAMER_LIBRARIES}
    ${GLESV2_LIBRARIES}
    ${EGL_LIBRARIES}
    ${GL_LIBRARIES}
    ${LIBDRM_LIBRARIES}
    ${GBM_LIBRARIES}
    Qt6::Core
    Qt6::Widgets
    Qt6::Qml
    Qt6::Quick
    Qt6::Network
    Qt6::Sql
    Qt6::WebSockets
    Qt6::OpenGL)
