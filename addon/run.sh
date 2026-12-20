#!/usr/bin/env bash
set -euo pipefail

export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/tmp/terrapin-runtime}"
mkdir -p "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"

CONFIG_ROOT="/config"
if [[ ! -d /config ]]; then
    CONFIG_ROOT="/var/lib"
fi
mkdir -p "$CONFIG_ROOT/terrapin"
export TERRAPIN_CONFIG_DIR="$CONFIG_ROOT"

if [[ -f /data/options.json ]]; then
    python3 - << 'PY'
import configparser, json, os, pathlib

opts = json.loads(pathlib.Path("/data/options.json").read_text())
conf_path = pathlib.Path(os.environ["TERRAPIN_CONFIG_DIR"]) / "terrapin" / "terrapin.conf"
cp = configparser.RawConfigParser()
cp.optionxform = str
if conf_path.exists():
    cp.read(conf_path)

def ensure(sec, key, val, overwrite=False):
    if not cp.has_section(sec):
        cp.add_section(sec)
    if overwrite or not cp.has_option(sec, key):
        cp.set(sec, key, str(val))

if opts.get("go2rtc_host"):
    ensure("go2rtc", "host", opts["go2rtc_host"], overwrite=True)
if opts.get("go2rtc_api_port"):
    ensure("go2rtc", "apiPort", opts["go2rtc_api_port"], overwrite=True)
if opts.get("go2rtc_rtsp_port"):
    ensure("go2rtc", "rtspPort", opts["go2rtc_rtsp_port"], overwrite=True)
if opts.get("ha_entity_id"):
    ensure("homeassistant", "cameraSelectEntity", opts["ha_entity_id"], overwrite=True)
if opts.get("output_width"):
    ensure("rtmp", "outputWidth", opts["output_width"], overwrite=False)
if opts.get("output_height"):
    ensure("rtmp", "outputHeight", opts["output_height"], overwrite=False)
if opts.get("output_framerate"):
    ensure("rtmp", "outputFramerate", opts["output_framerate"], overwrite=False)
if opts.get("video_bitrate_kbps"):
    ensure("rtmp", "bitrateKbps", opts["video_bitrate_kbps"], overwrite=False)
if "rtmp_enabled" in opts:
    ensure("rtmp", "enabled", "true" if opts["rtmp_enabled"] else "false", overwrite=False)
if opts.get("rtmp_url"):
    ensure("rtmp", "url", opts["rtmp_url"], overwrite=False)
if opts.get("rtmp_stream_key"):
    ensure("rtmp", "streamKey", opts["rtmp_stream_key"], overwrite=False)

with open(conf_path, "w") as f:
    cp.write(f, space_around_delimiters=False)
PY

    export TERRAPIN_WIDTH="$(python3 -c 'import json; print(json.load(open("/data/options.json")).get("output_width", 1920))')"
    export TERRAPIN_HEIGHT="$(python3 -c 'import json; print(json.load(open("/data/options.json")).get("output_height", 1080))')"
    export TERRAPIN_ENCODER="$(python3 -c 'import json; print(json.load(open("/data/options.json")).get("encoder_backend", "auto"))')"
fi

export TERRAPIN_HEADLESS=1
export QT_QPA_PLATFORM=wayland
export QT_WAYLAND_CLIENT_BUFFER_INTEGRATION=wayland-egl
export QT_WAYLAND_DISABLE_WINDOWDECORATION=1
export QSG_RENDER_LOOP=basic
export QSG_NO_VSYNC=1
export GST_GL_WINDOW=wayland
export GST_GL_PLATFORM=egl
export GST_GL_API=gles2
export WAYLAND_DISPLAY=terrapin-wl

echo "=== DRM / VA-API ==="
ls -la /dev/dri 2>&1 || true
vainfo 2>&1 | head -n 40 || true
for el in vah264enc vah264lpenc vah264dec vah265dec vapostproc; do
    if gst-inspect-1.0 "$el" >/dev/null 2>&1; then
        echo "gst: $el AVAILABLE"
    else
        echo "gst: $el not available"
    fi
done

STOPPING=0
APP_PID=""
cleanup() {
    STOPPING=1
    if [[ -n "$APP_PID" ]]; then
        kill -TERM "$APP_PID" 2>/dev/null || true
    fi
    if [[ -n "${WESTON_PID:-}" ]]; then
        kill "$WESTON_PID" 2>/dev/null || true
    fi
}
trap cleanup TERM INT EXIT

start_weston() {
    weston --backend=headless --use-gl --shell=kiosk-shell.so --no-config \
           --width=1280 --height=720 --socket="$WAYLAND_DISPLAY" --idle-time=0 &
    WESTON_PID=$!
    for _ in $(seq 1 50); do
        [[ -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]] && break
        sleep 0.1
    done
}

start_weston

while [[ "$STOPPING" -eq 0 ]]; do
    if ! kill -0 "$WESTON_PID" 2>/dev/null || [[ ! -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]]; then
        rm -f "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY"
        start_weston
    fi
    set +e
    /usr/local/bin/terrapin --headless &
    APP_PID=$!
    wait "$APP_PID"
    RC=$?
    APP_PID=""
    set -e
    if [[ "$STOPPING" -ne 0 || "$RC" -eq 0 ]]; then
        exit "$RC"
    fi
    echo "Terrapin exited with code $RC; restarting in 2s..." >&2
    sleep 2
done
