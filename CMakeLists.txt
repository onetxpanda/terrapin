cmake_minimum_required(VERSION 3.3)

message("Generated with config types: ${CMAKE_CONFIGURATION_TYPES}")

set(CMAKE_AUTOMOC ON)
add_compile_definitions(QT_DISABLE_DEPRECATED_BEFORE=0x050F00)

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

pkg_check_modules(AVAHI avahi-client REQUIRED)
pkg_check_modules(GLESV2 glesv2 REQUIRED)
pkg_check_modules(GL gl REQUIRED)
pkg_check_modules(EGL egl REQUIRED)
pkg_check_modules(LIBDRM libdrm REQUIRED)
pkg_check_modules(LIBCAMERA REQUIRED IMPORTED_TARGET libcamera)
pkg_check_modules(DBUS dbus-1 REQUIRED)

set(QTVERSION 5.15)

find_package(Qt5Core 5.15 REQUIRED)
find_package(Qt5Widgets REQUIRED)
find_package(Qt5Qml REQUIRED)
find_package(Qt5Quick REQUIRED Private)
find_package(Qt5Network REQUIRED)
find_package(Qt5Sql REQUIRED)
find_package(Qt5Gui CONFIG REQUIRED Private)
find_package(Qt5WebSockets REQUIRED)

find_package(Threads REQUIRED)

set(SRC_LIST
    src/avahi.cpp
    src/avahi.hpp
    src/constants.cpp
    src/constants.hpp
    src/main.cpp
    src/openweather.hpp
    src/openweather.cpp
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
    src/camera/dma_heaps.hpp
    src/camera/dma_heaps.cpp
    src/camera/libcameraglrendernode.hpp
    src/camera/libcameraglrendernode.cpp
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
    src/streaming/v4l2_capture.hpp
    src/streaming/v4l2_capture.cpp
    src/streaming/renderstream.hpp
    src/streaming/renderstream.cpp
    src/web/web.hpp
    src/web/web.cpp
    )

qt5_add_resources(RESOURCES terrapin.qrc)


add_executable(terrapin ${SRC_LIST} ${RESOURCES})

target_precompile_headers(terrapin PRIVATE ${CMAKE_SOURCE_DIR}/src/pch.hpp)

#link_directories(${GSTREAMER_LIBRARY_DIRS})

target_include_directories(terrapin PRIVATE ${Qt5Quick_PRIVATE_INCLUDE_DIRS} )
target_include_directories(terrapin PRIVATE ${Qt5Gui_PRIVATE_INCLUDE_DIRS} )
target_include_directories(terrapin PRIVATE ${GSTREAMER_INCLUDE_DIRS})
target_include_directories(terrapin PRIVATE ${LIBCAMERA_INCLUDE_DIRS})
#target_include_directories(terrapin PRIVATE ${CMAKE_SOURCE_DIR}/lib/ble_bridge_rs/include)
target_include_directories(terrapin PRIVATE src)

target_link_libraries(terrapin 
    Threads::Threads
    #$<$<CONFIG:Debug>:${CMAKE_SOURCE_DIR}/lib/ble_bridge_rs/target/debug/libble_bridge.a>
    #$<$<CONFIG:Release>:${CMAKE_SOURCE_DIR}/lib/ble_bridge_rs/target/release/libble_bridge.a>
    ${DBUS_LIBRARIES}
    ${CMAKE_DL_LIBS}
    ${AVAHI_LIBRARIES}
    ${LIBCAMERA_LIBRARIES}
    ${GSTREAMER_LIBRARIES}
    ${GLESV2_LIBRARIES}
    ${EGL_LIBRARIES}
    ${GL_LIBRARIES}
    ${LIBDRM_LIBRARIES}
    Qt5::Core
    Qt5::Widgets
    Qt5::Qml
    Qt5::Quick
    Qt5::Sql
    Qt5::GuiPrivate
    Qt5::QuickPrivate
    Qt5::WebSockets)
