FROM debian:trixie-slim AS builder

ARG REPO_URL="https://github.com/onetxpanda/terrapin.git"
ARG REPO_REF="main"

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    ccache \
    cmake \
    git \
    ninja-build \
    pkg-config \
    qt6-base-dev \
    qt6-declarative-dev \
    qt6-websockets-dev \
    libgstreamer1.0-dev \
    libgstreamer-plugins-base1.0-dev \
    libavahi-client-dev \
    libdbus-1-dev \
    libdrm-dev \
    libgbm-dev \
    libegl1-mesa-dev \
    libgles2-mesa-dev \
    libgl-dev \
  && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY . /ctx/

RUN if [ -f /ctx/CMakeLists.txt ]; then \
      cp -a /ctx/. /src/; \
    else \
      git clone --depth 1 --branch "${REPO_REF}" "${REPO_URL}" /src && \
      cp -a /ctx/run.sh /src/addon/run.sh; \
    fi

RUN --mount=type=cache,id=terrapin-ccache,target=/ccache \
    export CCACHE_DIR=/ccache \
           CCACHE_BASEDIR=/ \
           CCACHE_NOHASHDIR=true \
           CCACHE_MAXSIZE=1G \
           CCACHE_SLOPPINESS=time_macros,include_file_mtime,include_file_ctime && \
    cmake -G Ninja -B /build -S /src \
      -DCMAKE_BUILD_TYPE=Release \
      -DTERRAPIN_ENABLE_LIBCAMERA=OFF \
      -DTERRAPIN_USE_PCH=OFF \
      -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
      -DCMAKE_C_COMPILER_LAUNCHER=ccache && \
    cmake --build /build --parallel "$(nproc)" && \
    ccache -s

FROM debian:trixie-slim

ENV DEBIAN_FRONTEND=noninteractive
ENV LIBVA_DRIVER_NAME=iHD
ENV LIBVA_DRM_DEVICE=/dev/dri/renderD128
ENV GST_VA_ALL_DRIVERS=1
ENV GST_GL_WINDOW=wayland
ENV GST_GL_PLATFORM=egl
ENV GST_GL_API=gles2
ENV QT_WAYLAND_CLIENT_BUFFER_INTEGRATION=wayland-egl
ENV TERRAPIN_HEADLESS=1
ENV TERRAPIN_WEB_PORT=8099
ENV TERRAPIN_DIAG_PORT=8098
ENV TERRAPIN_WS_PORT=8081

RUN if [ -f /etc/apt/sources.list.d/debian.sources ]; then \
      sed -i 's/^Components: main$/Components: main contrib non-free non-free-firmware/' /etc/apt/sources.list.d/debian.sources; \
    fi \
  && apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates \
    fontconfig \
    fonts-dejavu-core \
    python3 \
    tzdata \
    weston \
    qt6-wayland \
    qt6-qpa-plugins \
    qml6-module-qtcore \
    qml6-module-qtqml \
    qml6-module-qtquick \
    qml6-module-qtquick-controls \
    qml6-module-qtquick-layouts \
    qml6-module-qtquick-window \
    qml6-module-qtquick-templates \
    gstreamer1.0-tools \
    gstreamer1.0-plugins-base \
    gstreamer1.0-plugins-good \
    gstreamer1.0-plugins-bad \
    gstreamer1.0-plugins-ugly \
    gstreamer1.0-libav \
    gstreamer1.0-gl \
    gstreamer1.0-qt6 \
    libqt6widgets6 \
    libqt6quick6 \
    libqt6sql6 \
    libqt6websockets6 \
    libqt6opengl6 \
    libavahi-client3 \
    libgbm1 \
    libdrm2 \
    libegl-mesa0 \
    libgl1-mesa-dri \
    libgles2 \
    libva2 \
    libva-drm2 \
    mesa-va-drivers \
    libvo-aacenc0 \
    librtmp1 \
    vainfo \
  && (apt-get install -y --no-install-recommends intel-media-va-driver-non-free 2>/dev/null || \
      apt-get install -y --no-install-recommends intel-media-va-driver 2>/dev/null || true) \
  && rm -rf /var/lib/apt/lists/* \
  && gst-inspect-1.0 qml6glsink glupload glcolorconvert flvmux rtmpsink voaacenc >/dev/null

COPY --from=builder /build/terrapin /usr/local/bin/terrapin
COPY --from=builder /src/addon/run.sh /run.sh
RUN chmod +x /run.sh

CMD ["/bin/bash", "/run.sh"]
