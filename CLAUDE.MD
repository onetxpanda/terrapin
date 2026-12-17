# Terrapin Project - Claude Code Documentation

## Project Overview
Terrapin is a baby tortoise safety monitoring system for Raspberry Pi 4, designed specifically for the Seeedstudio reTerminal. It captures video from a locally attached camera sensor, displays it on the reTerminal screen, and overlays the video with habitat information such as temperature, humidity, light/heat lamp status, and safety warnings.

## Technology Stack
- **Language**: C++17
- **UI Framework**: Qt 5.15 / QtQuick / QML
- **Build System**: CMake 3.3+ with Ninja
- **Video**: libcamera, GStreamer 1.18+, hardware h264 encoding
- **Graphics**: OpenGL ES 3.0, EGL
- **Platform**: Raspberry Pi 4 / reTerminal
- **Architecture**: Linux ARM (aarch64)

## Project Structure
```
/opt/terrapin/
├── src/                    # Main source code
│   ├── main.cpp           # Application entry point
│   ├── camera/            # Camera capture and rendering
│   ├── sensors/           # Sensor integration (BLE, HomeAssistant)
│   ├── streaming/         # Video streaming (h264, WebSockets, GStreamer)
│   ├── platform/          # Platform-specific code (reTerminal)
│   └── web/               # Web server component
├── qml/                   # QtQuick UI files
├── lib/                   # External libraries
├── images/                # Image resources
├── fonts/                 # Font resources
├── CMakeLists.txt        # Main build configuration
├── build.sh              # Build script
├── deploy.sh             # Deployment script
└── dep.sh                # Dependency installation script
```

## Key Components

### Camera System (`src/camera/`)
- **libcamera integration**: Zero-copy dmabuf rendering pipeline
- **OpenGL rendering**: Custom QtQuick element with YUV420 to RGBA conversion
- **Computer vision**: Motion/object detection capabilities

### Sensor Integration (`src/sensors/`)
- **Bluetooth LE**: Direct connection to SwitchBot devices
- **HomeAssistant**: Integration for various sensors
- **Monitoring**: Temperature, humidity, power usage tracking

### Video Streaming (`src/streaming/`)
- **Hardware encoding**: V4L2 M2M H264 encoder
- **Multiple outputs**: WebSocket streaming, GStreamer pipelines
- **Zero-copy pipeline**: DMABuf transfers from GPU to encoder
- **Selective rendering**: UI layers can be excluded from stream

### Platform Support (`src/platform/`)
- **reTerminal**: LED, buzzer, hardware button integration
- **Notifications**: SMS (Twilio), buzzer, LED alerts

## Build Instructions

### Dependencies
Install dependencies using:
```bash
sudo ./dep.sh
```

### Building
```bash
# Debug build (default)
./build.sh

# Release build
CMAKE_BUILD_TYPE=Release ./build.sh
```

The build uses `clazy` for Qt-specific static analysis and checking.

### Running
```bash
./run.sh
# or
./cmakebuild/Debug/terrapin
```

### Debugging
```bash
./debug.sh
```

## Development Notes

### Code Style
- C++17 standard
- Qt naming conventions for Qt/QML code
- Precompiled headers enabled (`src/pch.hpp`)

### Static Analysis
The build system uses `clazy` with checks for:
- Qt6 deprecated API fixes
- Qt6 header fixes
- Missing QObject macro
- Qt6 compatibility issues

### Important Environment Variables
- `QT_QPA_PLATFORM`: Set to "eglfs" for embedded display
- `QT_QPA_EGLFS_KMS_ATOMIC`: Enables atomic modesetting
- `QML_USE_GLYPHCACHE_WORKAROUND`: Works around OpenGL driver bug on VC4/V3D

### Testing
No automated test suite currently exists. Testing is manual.

### Linting/Type Checking
The project uses `clazy` during compilation for Qt-specific linting. Run a clean build to see all warnings:
```bash
rm -rf cmakebuild
./build.sh
```

## Current Work (from git status)
Modified files indicate active development in:
- QML UI (`qml/main.qml`)
- Constants/configuration (`src/constants.*`)
- Sensor system (`src/sensors/sensors.*`)
- GStreamer streaming output (`src/streaming/gst_stream_output.*`)
- Stream management (`src/streaming/stream_output.*`, `renderstream.cpp`)

New files:
- `go2rtc.yaml`: Configuration for go2rtc streaming server
- `stream.sdp`: SDP file for streaming configuration

## Hardware Requirements
- Raspberry Pi 4 (4GB+ recommended)
- Seeedstudio reTerminal
- CSI camera sensor
- Optional: SwitchBot sensors, heat lamps with power monitoring

## Security Considerations
- No secrets/keys should be committed
- SMS notifications via Twilio require API credentials (store separately)
- HomeAssistant integration requires network access