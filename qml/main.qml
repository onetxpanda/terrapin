/*
 * This is the top level user interface for the application.
 
 * Note that if you need to change this file you should be aware of the reason
 * the elements are arranged this way. Everything visible on the screen MUST
 * be inside the Item with id "rootObject", which allows for the entire interface
 * to be rotated in real-time for devices which have portrait orientation screens.
 * This does not affect the video stream, only the locally attached screen.
 
 * To include elements in the encoded video stream/recording, add them as child
 * elements of the RenderStream. Anything outside that element will only appear
 * on the local screen. This is intended to allow for local display of settings
 * and other overlays that you would not want to be "burned-in" to the video stream
 * or any recordings made from it. 
 *
 * The RenderStream element takes care of all the details to make that work properly,
 * however you may encounter problems if you attempt to resize that element or the
 * outer "rootObject" while the application is running as it was designed for embedded
 * linux platforms without a window manager.
 *
 */
import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

//import GSTCameraItem 1.0
import CameraItem 1.0
import CameraManager 1.0
import ReTerminal 1.0
import RenderStream 1.0
import Go2RtcClient 1.0
import MaskManager 1.0
import SensorTypes 1.0
import Sensors 1.0

ApplicationWindow {
    id: window
    visible: true
    width: headlessMode ? 1280 : Screen.width
    height: headlessMode ? 720 : Screen.height

    property bool breakingNewsEnabled: false
    property string breakingNewsStyle: "breaking"
    property string breakingNewsIcon: "hibiscus"
    property string breakingNewsSize: "normal"
    property string breakingNewsKicker: "BREAKING NEWS"
    property string breakingNewsHeadline: ""
    property string breakingNewsSubline: ""
    property string breakingNewsDefaultPosition: "bottom-full"
    property var breakingNewsCameraPositions: ({})
    property double breakingNewsExpiresAtMs: 0
    property var channelOverlays: ({})

    function applyChannelOverlays(cfg) {
        if (!cfg) return
        channelOverlays = cfg
        syncOverlayLayout(true)
    }

    function interleaveBioSlides(staticSlides, statsSlides) {
        var st = staticSlides || []
        var lv = statsSlides || []
        if (lv.length === 0) return st
        if (st.length === 0) return lv
        var out = []
        var pairs = Math.max(st.length, lv.length)
        for (var i = 0; i < pairs; ++i) {
            out.push(st[i % st.length])
            out.push(lv[i % lv.length])
        }
        return out
    }

    readonly property string activeBreakingNewsPosition: {
        var key = window.activeCameraKey || ""
        var map = window.breakingNewsCameraPositions
        if (key.length > 0 && map && map[key]) {
            var entry = map[key]
            if (typeof entry === "object" && entry.mode) return String(entry.mode)
            return String(entry)
        }
        return window.breakingNewsDefaultPosition || "bottom-full"
    }

    function applyBreakingNews(cfg) {
        if (!cfg) return
        breakingNewsStyle = (cfg.style && String(cfg.style).length > 0) ? String(cfg.style) : "breaking"
        breakingNewsIcon = (cfg.icon && String(cfg.icon).length > 0) ? String(cfg.icon) : "hibiscus"
        breakingNewsSize = (cfg.size && String(cfg.size).length > 0) ? String(cfg.size) : "normal"
        breakingNewsKicker = (cfg.kicker !== undefined && cfg.kicker !== null) ? String(cfg.kicker).trim() : ""
        breakingNewsHeadline = (cfg.headline || "").trim()
        breakingNewsSubline = (cfg.subline || "").trim()
        breakingNewsDefaultPosition = (cfg.defaultPosition && String(cfg.defaultPosition).length > 0) ? String(cfg.defaultPosition) : "bottom-full"
        breakingNewsCameraPositions = cfg.cameraPositions || ({})
        breakingNewsExpiresAtMs = Number(cfg.expiresAtMs || 0)
        breakingNewsEnabled = !!cfg.enabled && breakingNewsHeadline.length > 0
        syncOverlayLayout(true)
    }

    // ── Active Tortoise Bounding Box (houseBox indoors, yardBox outdoors) ──
    function cameraMatchesTarget(targetName) {
        var list = window.activeCameras
        var idx = cameraSwitcher.currentIndex
        if (idx < 0 || idx >= list.length) return false
        var target = String(targetName || "").toLowerCase()
        if (target.length === 0) return false
        var sn = (list[idx].streamName || "").toLowerCase()
        var nm = (list[idx].name || "").toLowerCase()
        return sn === target || nm === target || (sn.length > 0 && sn.indexOf(target) >= 0) || (nm.length > 0 && nm.indexOf(target) >= 0)
    }

    readonly property bool activeCameraMatchesHouseBox: cameraMatchesTarget(sensors.houseBoxCamera || "tortoise_camera")
    readonly property bool activeCameraMatchesYardBox: cameraMatchesTarget(sensors.yardBoxCamera || "yard_camera")
    readonly property bool usingHouseBox: activeCameraMatchesHouseBox && sensors.hasHouseBox
    readonly property bool usingYardBox: !usingHouseBox && activeCameraMatchesYardBox && sensors.hasYardBox
    readonly property bool hasActiveTortoiseBox: usingHouseBox || usingYardBox
    readonly property double activeBoxX1: usingHouseBox ? sensors.houseBoxX1 : (usingYardBox ? sensors.yardBoxX1 : 0)
    readonly property double activeBoxY1: usingHouseBox ? sensors.houseBoxY1 : (usingYardBox ? sensors.yardBoxY1 : 0)
    readonly property double activeBoxX2: usingHouseBox ? sensors.houseBoxX2 : (usingYardBox ? sensors.yardBoxX2 : 0)
    readonly property double activeBoxY2: usingHouseBox ? sensors.houseBoxY2 : (usingYardBox ? sensors.yardBoxY2 : 0)
    readonly property double activeBoxCx: usingHouseBox ? sensors.houseBoxCx : (usingYardBox ? sensors.yardBoxCx : 50)
    readonly property double activeBoxCy: usingHouseBox ? sensors.houseBoxCy : (usingYardBox ? sensors.yardBoxCy : 50)

    readonly property string preferredPipCorner: (activePipConfig && activePipConfig.corner) ? activePipConfig.corner : "top-right"
    readonly property string preferredActivityCorner: (window.channelOverlays && window.channelOverlays.activity && window.channelOverlays.activity.corner)
        ? String(window.channelOverlays.activity.corner) : "bottom-left"
    readonly property string preferredBioCorner: (window.channelOverlays && window.channelOverlays.bio && window.channelOverlays.bio.corner)
        ? String(window.channelOverlays.bio.corner) : "bottom-right"
    readonly property string preferredCountdownPosition: (window.channelOverlays && window.channelOverlays.countdown && window.channelOverlays.countdown.position)
        ? String(window.channelOverlays.countdown.position) : "top-center"
    readonly property string preferredWatermarkCorner: (window.channelOverlays && window.channelOverlays.watermark && window.channelOverlays.watermark.corner)
        ? String(window.channelOverlays.watermark.corner) : "top-right"
    readonly property bool avoidTortoiseOverlays: settings.avoidTortoiseOverlays

    // Single declarative layout snapshot fed to C++ OverlayLayout (handles mutual exclusion,
    // mid-side grid stacking, and tortoise avoidance across house & yard cameras).
    readonly property var layoutInputSnapshot: ({
        cameraKey: window.activeCameraKey || "",
        avoidTortoise: window.avoidTortoiseOverlays,
        tickerActive: !!(typeof tickerOverlay !== "undefined" && tickerOverlay && tickerOverlay.shouldShow),
        hudVisible: settings.showEnvironmentalOverlay,
        hudCorner: settings.hudCorner || "top-left",
        hudWidth: (typeof plcCornerHud !== "undefined" && plcCornerHud) ? plcCornerHud.width : 545,
        hudHeight: (typeof plcCornerHud !== "undefined" && plcCornerHud) ? plcCornerHud.naturalHeight : 240,
        warningVisible: !!(typeof warningPill !== "undefined" && warningPill && warningPill.visible),
        warningHeight: (typeof warningPill !== "undefined" && warningPill) ? warningPill.height : 0,
        newsSize: window.breakingNewsSize || "normal",
        tortoiseBox: {
            valid: window.hasActiveTortoiseBox,
            x1Pct: window.activeBoxX1,
            y1Pct: window.activeBoxY1,
            x2Pct: window.activeBoxX2,
            y2Pct: window.activeBoxY2,
            cxPct: window.activeBoxCx,
            cyPct: window.activeBoxCy
        },
        items: {
            pip: {
                active: !!(activePipConfig && activePipConfig.enabled && activePipConfig.sourceStream),
                preferred: window.preferredPipCorner,
                width: (typeof pipOverlay !== "undefined" && pipOverlay) ? pipOverlay.width : 545,
                naturalHeight: (typeof pipOverlay !== "undefined" && pipOverlay) ? pipOverlay.naturalHeight : 320,
                actualHeight: (typeof pipOverlay !== "undefined" && pipOverlay) ? pipOverlay.naturalHeight : 320
            },
            news: {
                active: window.breakingNewsEnabled && window.breakingNewsHeadline.length > 0,
                preferred: window.activeBreakingNewsPosition,
                width: (typeof newsOverlay !== "undefined" && newsOverlay) ? newsOverlay.width : 545,
                naturalHeight: (typeof newsOverlay !== "undefined" && newsOverlay) ? newsOverlay.naturalHeight : 135,
                actualHeight: (typeof newsOverlay !== "undefined" && newsOverlay) ? newsOverlay.naturalHeight : 135
            },
            activity: {
                active: !!(typeof activityLogOverlay !== "undefined" && activityLogOverlay && activityLogOverlay.active),
                preferred: window.preferredActivityCorner,
                width: (typeof activityLogOverlay !== "undefined" && activityLogOverlay) ? activityLogOverlay.width : 545,
                naturalHeight: (typeof activityLogOverlay !== "undefined" && activityLogOverlay) ? activityLogOverlay.naturalHeight : 120,
                actualHeight: (typeof activityLogOverlay !== "undefined" && activityLogOverlay) ? activityLogOverlay.naturalHeight : 120
            },
            bio: {
                active: !!(typeof bioCardOverlay !== "undefined" && bioCardOverlay && bioCardOverlay.shouldShow),
                preferred: window.preferredBioCorner,
                width: (typeof bioCardOverlay !== "undefined" && bioCardOverlay) ? bioCardOverlay.width : 545,
                naturalHeight: (typeof bioCardOverlay !== "undefined" && bioCardOverlay) ? bioCardOverlay.naturalHeight : 180,
                actualHeight: (typeof bioCardOverlay !== "undefined" && bioCardOverlay) ? bioCardOverlay.naturalHeight : 180
            },
            countdown: {
                active: !!(typeof countdownOverlay !== "undefined" && countdownOverlay && countdownOverlay.active),
                preferred: window.preferredCountdownPosition,
                width: (typeof countdownOverlay !== "undefined" && countdownOverlay) ? countdownOverlay.naturalWidth : 280,
                naturalHeight: (typeof countdownOverlay !== "undefined" && countdownOverlay) ? countdownOverlay.naturalHeight : 64,
                actualHeight: (typeof countdownOverlay !== "undefined" && countdownOverlay) ? countdownOverlay.naturalHeight : 64
            },
            watermark: {
                active: !!(typeof watermarkOverlay !== "undefined" && watermarkOverlay && watermarkOverlay.active),
                preferred: window.preferredWatermarkCorner,
                width: (typeof watermarkOverlay !== "undefined" && watermarkOverlay) ? watermarkOverlay.width : 220,
                naturalHeight: (typeof watermarkOverlay !== "undefined" && watermarkOverlay) ? watermarkOverlay.naturalHeight : 64,
                actualHeight: (typeof watermarkOverlay !== "undefined" && watermarkOverlay) ? watermarkOverlay.naturalHeight : 64
            }
        }
    })

    property bool pendingLayoutImmediate: false

    function syncOverlayLayout(immediate) {
        if (immediate) pendingLayoutImmediate = true
        if (!layoutSyncTimer.running) layoutSyncTimer.start()
    }

    Timer {
        id: layoutSyncTimer
        interval: 0
        repeat: false
        onTriggered: {
            var imm = window.pendingLayoutImmediate
            window.pendingLayoutImmediate = false
            if (typeof overlayLayout !== "undefined" && overlayLayout) {
                overlayLayout.updateFromQml(window.layoutInputSnapshot, imm)
            }
        }
    }

    onLayoutInputSnapshotChanged: syncOverlayLayout(false)

    Timer {
        id: avoidanceDwellTimer
        interval: 500
        repeat: true
        running: (typeof overlayLayout !== "undefined" && overlayLayout) ? overlayLayout.needsDwellTick : false
        onTriggered: overlayLayout.tickDwell()
    }

    property var enabledLocalCameraIndices: {
        var list = []
        if (cameraManager.cameraCount > 0 && settings.localCamera0Enabled) {
            list.push(0)
        }
        if (cameraManager.cameraCount > 1 && settings.localCamera1Enabled) {
            list.push(1)
        }
        return list
    }

    property var activeLocalCamera: localCameraRepeater.count > 0 ? localCameraRepeater.itemAt(0) : null
    property int activeCameraIndex: cameraSwitcher.currentIndex
    property string webMaskPeekKey: ""
    property bool activeCameraIsYard: {
        var list = window.activeCameras
        var idx = cameraSwitcher.currentIndex
        if (idx < 0 || idx >= list.length) {
            return false
        }
        var hay = ((list[idx].title || "") + " " + (list[idx].name || "") + " " + (list[idx].streamName || "")).toLowerCase()
        return hay.indexOf("yard") >= 0 || hay.indexOf("outdoor") >= 0 || hay.indexOf("porch") >= 0 || hay.indexOf("pen") >= 0
    }
    property string activeCameraKey: {
        var list = window.activeCameras
        var idx = cameraSwitcher.currentIndex
        if (idx < 0 || idx >= list.length) {
            return ""
        }
        return list[idx].name || ""
    }
    function getActiveCameraFps() {
        var idx = cameraSwitcher.currentIndex
        var localCount = localCameraRepeater.count
        if (idx < 0) return 0.0
        if (idx < localCount) {
            var lc = localCameraRepeater.itemAt(idx)
            return (lc && lc.measuredFramerate) ? Number(lc.measuredFramerate) : 0.0
        }
        var rc = remoteStreamRepeater.itemAt(idx - localCount)
        return (rc && rc.measuredFps) ? Number(rc.measuredFps) : 0.0
    }
    function getActiveCameraDecInFps() {
        var idx = cameraSwitcher.currentIndex
        var localCount = localCameraRepeater.count
        if (idx < localCount) return getActiveCameraFps()
        var rc = remoteStreamRepeater.itemAt(idx - localCount)
        return (rc && rc.decInFps) ? Number(rc.decInFps) : 0.0
    }
    function getActiveCameraDecOutFps() {
        var idx = cameraSwitcher.currentIndex
        var localCount = localCameraRepeater.count
        if (idx < localCount) return getActiveCameraFps()
        var rc = remoteStreamRepeater.itemAt(idx - localCount)
        return (rc && rc.decOutFps) ? Number(rc.decOutFps) : 0.0
    }
    property var activePipConfig: {
        var _rev = go2rtc.pipRevision
        if (!activeCameraKey || activeCameraKey.length === 0) {
            return { enabled: false, sourceStream: "", corner: "top-right", sizePercent: 24, label: "" }
        }
        return go2rtc.pipConfigFor(activeCameraKey)
    }
    property var activeCameras: {
        var _metaRefresh = go2rtc.filteredStreams
        var list = []
        var idx = 0
        for (var i = 0; i < window.enabledLocalCameraIndices.length; i++) {
            var camIdx = window.enabledLocalCameraIndices[i]
            var desc = camIdx < cameraManager.availableCameras.length ? cameraManager.availableCameras[camIdx] : ""
            list.push({
                index: idx++,
                name: "local_" + camIdx,
                title: "Local Camera " + camIdx,
                detail: desc.length > 0 ? desc : "Local",
                kind: "local"
            })
        }
        for (var j = 0; j < go2rtc.activeStreams.length; j++) {
            var sName = go2rtc.activeStreams[j]
            list.push({
                index: idx++,
                name: go2rtc.groupKeyFor(sName),
                streamName: sName,
                title: go2rtc.displayNameFor(sName),
                detail: go2rtc.detailFor(sName),
                kind: "remote"
            })
        }
        return list
    }

    function openMaskEditor(camIndex, camKey, camTitle) {
        selectCameraIndex(camIndex)
        if (settingsPopupLoader.item) {
            settingsPopupLoader.item.visible = false
        }
        if (maskEditorLoader.item) {
            maskEditorLoader.item.cameraKey = camKey
            maskEditorLoader.item.cameraTitle = camTitle
            maskEditorLoader.item.visible = true
        }
    }

    function selectCameraIndex(idx) {
        if (cameraSwitcher.count <= 0) {
            return
        }
        if (idx < 0) {
            idx = 0
        }
        if (idx >= cameraSwitcher.count) {
            idx = cameraSwitcher.count - 1
        }
        cameraSwitcher.currentIndex = idx
        var list = window.activeCameras
        if (idx >= 0 && idx < list.length) {
            settings.activeCameraKey = list[idx].name
            settings.sync()
            sensors.notifyCameraSelected(list[idx].title)
        }
    }

    function restoreSavedCamera() {
        var list = window.activeCameras
        if (list.length <= 0) {
            return
        }
        var targetIdx = -1
        var saved = settings.activeCameraKey || ""
        if (saved.length > 0) {
            for (var i = 0; i < list.length; i++) {
                if (list[i].name === saved || list[i].streamName === saved) {
                    targetIdx = i
                    break
                }
            }
        }
        if (targetIdx < 0) {
            targetIdx = (cameraSwitcher.currentIndex >= 0 && cameraSwitcher.currentIndex < list.length)
                ? cameraSwitcher.currentIndex : 0
            // Never overwrite a saved camera key before go2rtc finishes populating all streams
            if (saved.length === 0) {
                settings.activeCameraKey = list[targetIdx].name
                settings.sync()
            }
        }
        if (targetIdx < cameraSwitcher.count && cameraSwitcher.currentIndex !== targetIdx) {
            cameraSwitcher.currentIndex = targetIdx
        }
    }

    function syncHaCameraOptions() {
        var list = window.activeCameras
        var titles = []
        for (var i = 0; i < list.length; i++) {
            titles.push(list[i].title)
        }
        var activeTitle = (cameraSwitcher.currentIndex >= 0 && cameraSwitcher.currentIndex < titles.length)
            ? titles[cameraSwitcher.currentIndex] : ""
        sensors.syncCameraOptions(titles, activeTitle)
    }

    onActiveCamerasChanged: {
        restoreSavedCamera()
        syncHaCameraOptions()
    }

    function execLater(contextObject, delay, callback, args) {
        var timer = Qt.createQmlObject("import QtQml; Timer { }", contextObject);
        timer.interval = delay === undefined ? 100 : delay
        timer.repeat = false
        timer.triggered.connect(() => {
                                    callback(args)
                                    timer.destroy()
                                })
        timer.start()
    }

    Settings {
        id: homeAssistantSettings
        objectName: "homeAssistantSettings"

        category: "homeassistant"

        property bool enabled: false
        property bool mdns: true
        property string heaterPowerEntity: ""
        property string heaterSwitchEntity: ""
        property string lightPowerEntity: ""
        property string lightSwitchEntity: ""
        property string temperatureEntity: ""
        property string humidityEntity: ""
        property string indoorTemperatureEntity: ""
        property string indoorHumidityEntity: ""
        property string thermalImageEntity: ""

        // Variant A PLC Corner HUD entities
        property string houseTempEntity: "sensor.tortoise_plc_effective_temperature"
        property string houseHumidityEntity: "sensor.tortoise_plc_humidity"
        property string thermostatEntity: "climate.tortoise_plc_tortoise_thermostat"
        property string uvSwitchEntity: "switch.tortoise_plc_uv_light"
        property string fanEntity: ""
        property string floorTempEntity: "sensor.p1_center_temperature"
        property string shellTempEntity: "sensor.tortoise_shell_temperature"
        property string shellValidEntity: "binary_sensor.tortoise_shell_valid"
        property string houseBoxEntity: "sensor.tortoise_house_box"
        property string yardBoxEntity: "sensor.tortoise_yard_box"
        property string thermalPositionEntity: "sensor.tortoise_thermal_position"
        property string thermalCameraInUseEntity: "sensor.esp32_p4_dev_kit_thermal_camera_in_use"
        property string yardTempEntity: "sensor.back_porch_sensor_temperature"
        property string yardHumidityEntity: "sensor.back_porch_sensor_humidity"
        property string weatherEntity: "weather.home"
    }

    Settings {
        id: bleSettings

        category: "ble"

        property bool enabled: false
        property string heaterAddress: ""
        property string lightAddress: ""
        property string temperatureAddress: ""
        property string humidityAddress: ""
        property string indoorTemperatureAddress: ""
        property string indoorHumidityAddress: ""
        property string thermalImageAddress: ""
    }
    
    Settings {
        id: settings
        objectName: "appSettings"

        property bool notificationsEnabled: false
        property bool buzzerEnabled: false
        property bool showTimeOverlay: true
        property bool showEnvironmentalOverlay: true
        property string hudCorner: "top-left"
        property bool showHudHeader: true
        property bool showYardTitleWeather: false
        property bool showYardForecast: true
        property bool showTortoiseTag: true
        property bool showTortoiseBox: false
        property bool avoidTortoiseOverlays: false
        property bool showStatsOverlay: false
        property bool localCamera0Enabled: true
        property bool localCamera1Enabled: true
        property string activeCameraKey: ""

        property var breakingNewsBeginTime: 0

        property int temperatureMin: 65
        property int temperatureMax: 95

        property int humidityMin: 40
        property int humidityMax: 70

        property int indoorTemperatureMin: 65
        property int indoorTemperatureMax: 95

        property int indoorHumidityMin: 40
        property int indoorHumidityMax: 70

        property int outdoorTemperatureMin: 65
        property int outdoorTemperatureMax: 95

        property int outdoorHumidityMin: 40
        property int outdoorHumidityMax: 70

        property int lightPowerMin: 10
        property int lightPowerMax: 100

        property int heaterPowerMin: 60
        property int heaterPowerMax: 150
    }

    CameraManager {
        id: cameraManager
        objectName: "cameraManager"
    }

    Go2RtcClient {
        id: go2rtc
        objectName: "go2rtc"
    }

    MaskManager {
        id: maskManager
        objectName: "maskManager"
    }
    
    Component.onCompleted: function() {
        cameraManager.run()
        go2rtc.run()
        renderStream.run()
        sensors.run()
        restoreSavedCamera()
        syncHaCameraOptions()
        syncOverlayLayout(true)
    }

    Timer {
        interval: 100; 
        running: true; 
        repeat: true
        property bool cleared: false
        onTriggered: {
             var now = (new Date).getTime();
             //if (settings.breakingNewsBeginTime - now >= 3600 * 1000) {
                // turn breaking news back off so it doesn't stick forever
                //settings.breakingNewsState = 0
                //renderStream.state = window.breaking_news_states[settings.breakingNewsState];
             //}

             if (
                 sensors.connectionState == SensorTypes.Connection.Connected
                 && sensors.heaterPowerState == SensorTypes.State.Normal
                 //&& sensors.humidifierState == SensorTypes.State.Normal
             ) {
                    if (!cleared) {
                        reTerminal.setLed(ReTerminal.Led.StaRed, false);
                        reTerminal.setLed(ReTerminal.Led.Buzzer, false);
                        warningOverlay.text = ""
                        cleared = true
                    }
            } else {
                cleared = false
            }
        }
    }

    ReTerminal {
        id: reTerminal
        objectName: "reTerminal"
    }

    Sensors {
        id: sensors
        objectName: "sensors"

        temperatureMin: settings.temperatureMin
        temperatureMax: settings.temperatureMax

        humidityMin: settings.humidityMin
        humidityMax: settings.humidityMax

        indoorTemperatureMin: settings.indoorTemperatureMin
        indoorTemperatureMax: settings.indoorTemperatureMax

        indoorHumidityMin: settings.indoorHumidityMin
        indoorHumidityMax: settings.indoorHumidityMax

        lightPowerMin: settings.lightPowerMin
        lightPowerMax: settings.lightPowerMax

        heaterPowerMin: settings.heaterPowerMin
        heaterPowerMax: settings.heaterPowerMax

        onConnectionStateChanged: function(connectionState) {
            switch (sensors.connectionState) {
                case SensorTypes.Connection.Connected:
                {
                    break;
                }
                case SensorTypes.Connection.Disconnected:
                {
                    var warningText = "Disconnected";
                    warningOverlay.text = warningText;
                    reTerminal.setLed(ReTerminal.Led.StaRed, true);
                    break;
                }
                default: {
                    break;
                }
            }
        }

        onCameraSelectRequested: function(cameraTitle) {
            var list = window.activeCameras
            var target = (cameraTitle || "").toLowerCase()
            for (var i = 0; i < list.length; i++) {
                if ((list[i].title || "").toLowerCase() === target ||
                    (list[i].name || "").toLowerCase() === target ||
                    (list[i].streamName || "").toLowerCase() === target) {
                    settings.activeCameraKey = list[i].name
                    settings.sync()
                    if (i < cameraSwitcher.count && cameraSwitcher.currentIndex !== i) {
                        cameraSwitcher.currentIndex = i
                    }
                    break
                }
            }
        }

        onHumidifierStateChanged: function(state) {
            switch (sensors.humidifierState) {
                case SensorTypes.State.Low: {
                    //var warningText = "Humidifier water low";
                    //warningOverlay.text = warningText;
                    //reTerminal.setLed(ReTerminal.Led.StaRed, true);
                    break;
                }
                default: {
                    break;
                }
            }
        }

        onHeaterPowerStateChanged: function(state) {
            switch (sensors.heaterPowerState) {
                case SensorTypes.State.Low:
                {
                    //var warningText = "Heater power low";
                    //warningOverlay.text = warningText;
                    //reTerminal.setLed(ReTerminal.Led.StaRed, true);
                    break;
                }
                case SensorTypes.State.High:
                {
                    //var warningText = "Heater power high";
                    //warningOverlay.text = warningText;
                    //reTerminal.setLed(ReTerminal.Led.StaRed, true);
                    break;
                }
                default: {
                    break;
                }
            }
        }
    }

    Shortcut {
        sequence: "A" // F1
        context: Qt.ApplicationShortcut
        onActivated: {
            window.selectCameraIndex(0)
        }
    }

    Shortcut {
        sequence: "S" // F2
        context: Qt.ApplicationShortcut
        onActivated: {
            if (cameraSwitcher.count > 1) {
                window.selectCameraIndex(1)
            }
        }
    }

    Shortcut {
        sequence: "D" // F3
        context: Qt.ApplicationShortcut
        onActivated: {
            if (cameraSwitcher.count > 2) {
                window.selectCameraIndex(2)
            } else if (cameraSwitcher.count > 0) {
                cameraSwitcher.currentIndex = (cameraSwitcher.currentIndex + 1) % cameraSwitcher.count
            }
        }
    }

    Shortcut {
        sequence: "F" // F4
        context: Qt.ApplicationShortcut
        onActivated: {
            reTerminal.setBacklightEnabled(!reTerminal.getBacklightEnabled())
        }
    }

    function togglelight() {
            // Attempt to set the state using both methods, allows for fallback if HA is
            // temporarily unavailable
            if (homeAssistantSettings.enabled) {
                if (homeAssistantSettings.lightSwitchEntity.length > 0) {
                    sensors.toggleLightState(SensorTypes.ControlType.HomeAssistant, homeAssistantSettings.lightSwitchEntity);
                } else {
                    console.log(`Warning: no Home Assistant light switch entity configured`);
                }
            }
            
            if (bleSettings.enabled) {
                if (bleSettings.lightAddress.length > 0) {
                    sensors.toggleLightState(SensorTypes.ControlType.BLE, bleSettings.lightAddress);
                } else {
                    console.log(`Warning: no Bluetooth LE light address configured`);
                }
            }
    }

    Item {
        id: rootObject
        objectName: "rootObject"
        width: (!headlessMode && Screen.width < Screen.height) ? window.height : window.width
        height: (!headlessMode && Screen.width < Screen.height) ? window.width : window.height

        transform: Rotation {
            angle: (!headlessMode && Screen.width < Screen.height) ? 90 : 0
            origin.x: window.width / 2
            origin.y: window.width / 2
        }

        Loader {
            id: settingsPopupLoader
            active: !headlessMode
            anchors.fill: parent
            z: 10
            sourceComponent: Rectangle {
                id: settingsPopup
                visible: false
                color: "transparent"

                SettingsWindow {
                    id: settingsWindow
                    anchors.fill: parent

                    onClose: function() {
                        settingsPopup.visible = false
                    }
                }
            }
        }

        Loader {
            id: maskEditorLoader
            active: !headlessMode
            anchors.fill: parent
            z: 15
            sourceComponent: MaskEditorOverlay {
                id: maskEditor
                visible: false

                onDone: {
                    maskEditor.visible = false
                    if (settingsPopupLoader.item) {
                        settingsPopupLoader.item.visible = true
                    }
                }
            }
        }

        property bool anyOverlayOpen: (settingsPopupLoader.item && settingsPopupLoader.item.visible) ||
                                      (maskEditorLoader.item && maskEditorLoader.item.visible)

        Rectangle {
            id: cameraBadge
            visible: !headlessMode && !rootObject.anyOverlayOpen && window.activeCameras.length > 0
            z: 5
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 16
            radius: 10
            color: "#CC0D1218"
            border.color: "#2C3947"
            border.width: 1
            implicitWidth: cameraBadgeRow.implicitWidth + 24
            implicitHeight: cameraBadgeRow.implicitHeight + 14

            RowLayout {
                id: cameraBadgeRow
                anchors.centerIn: parent
                spacing: 10

                Rectangle {
                    width: 8
                    height: 8
                    radius: 4
                    color: "#4CD4A4"
                }

                Text {
                    text: {
                        var list = window.activeCameras
                        var idx = cameraSwitcher.currentIndex
                        return (idx >= 0 && idx < list.length) ? list[idx].title : ""
                    }
                    color: "#F0F4F8"
                    font.pixelSize: 16
                    font.bold: true
                }

                Text {
                    visible: text.length > 0
                    text: {
                        var list = window.activeCameras
                        var idx = cameraSwitcher.currentIndex
                        return (idx >= 0 && idx < list.length) ? list[idx].detail : ""
                    }
                    color: "#98A8B8"
                    font.pixelSize: 14
                }

                Text {
                    visible: window.activeCameras.length > 1
                    text: (cameraSwitcher.currentIndex + 1) + "/" + window.activeCameras.length
                    color: "#4CD4A4"
                    font.pixelSize: 14
                    font.bold: true
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    if (cameraSwitcher.count > 1) {
                        window.selectCameraIndex((cameraSwitcher.currentIndex + 1) % cameraSwitcher.count)
                    }
                }
            }
        }

        MouseArea {
            id: renderStreamTapArea
            anchors.fill: parent
            z: 2
            enabled: !headlessMode && !rootObject.anyOverlayOpen

            onPressAndHold: function(mouse) {
                if (settingsPopupLoader.item && !settingsPopupLoader.item.visible) {
                    settingsPopupLoader.item.visible = true
                }
            }
        }

        RenderStream {
            id: renderStream
            objectName: "renderStream"

            width: 1920
            height: 1080

            layer.enabled: true
            layer.textureSize: Qt.size(
                renderStream.outputWidth > 0 ? renderStream.outputWidth : (headlessStreamWidth > 0 ? headlessStreamWidth : 1920),
                renderStream.outputHeight > 0 ? renderStream.outputHeight : (headlessStreamHeight > 0 ? headlessStreamHeight : 1080)
            )
            layer.smooth: true
            transformOrigin: Item.TopLeft
            scale: Math.min(rootObject.width / width, rootObject.height / height)

            StackLayout {
                id: cameraSwitcher
                anchors.fill: parent

                currentIndex: 0

                onCurrentIndexChanged: {
                    renderStream.forceKeyframe()
                }

                onCountChanged: {
                    if (count > 0 && currentIndex >= count) {
                        currentIndex = count - 1
                    }
                    if (count > 0 && count >= window.activeCameras.length) {
                        window.restoreSavedCamera()
                    }
                }

                Repeater {
                    id: localCameraRepeater
                    model: window.enabledLocalCameraIndices

                    CameraItem {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        cameraManager: cameraManager
                        cameraIndex: modelData

                        framerate: modelData === 0 ? 30 : 25
                        aemode: CameraItem.ExposureMode.Normal
                        afmode: CameraItem.AutoFocusMode.Manual
                        lensPosition: 0.5
                        orientation: modelData === 0 ? CameraItem.Orientation.Rotate180 : CameraItem.Orientation.Rotate0
                        forceRotate: false

                        Component.onCompleted: {
                            if (cameraManager.cameraCount > cameraIndex) {
                                run()
                            }
                        }

                        PrivacyMaskOverlay {
                            anchors.fill: parent
                            cameraKey: "local_" + modelData
                            peek: (maskEditorLoader.item !== null && maskEditorLoader.item.visible && maskEditorLoader.item.cameraKey === ("local_" + modelData) && maskEditorLoader.item.peek) ||
                                  (window.webMaskPeekKey === ("local_" + modelData))
                        }

                        StatsOverlay {
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 6
                            anchors.left: parent.left
                            anchors.leftMargin: 6
                            visible: settings.showStatsOverlay
                            measuredCameraFramerate: parent.measuredFramerate
                        }
                    }
                }

                Repeater {
                    id: remoteStreamRepeater
                    model: go2rtc.activeStreams

                    RemoteStreamView {
                        streamName: modelData
                        isActive: cameraSwitcher.currentIndex === (localCameraRepeater.count + index)
                    }
                }
            }

            PickleBubbleOverlay {
                id: pickleBubbleOverlay
                anchors.fill: parent
                z: 7
                active: !!(window.channelOverlays && window.channelOverlays.bubble && window.channelOverlays.bubble.enabled) &&
                        window.hasActiveTortoiseBox
                mode: (window.channelOverlays && window.channelOverlays.bubble && window.channelOverlays.bubble.mode)
                    ? String(window.channelOverlays.bubble.mode) : "thought"
                text: (window.channelOverlays && window.channelOverlays.bubble && window.channelOverlays.bubble.text)
                    ? String(window.channelOverlays.bubble.text) : ""
                x1Pct: window.activeBoxX1
                y1Pct: window.activeBoxY1
                x2Pct: window.activeBoxX2
                y2Pct: window.activeBoxY2
                cxPct: window.activeBoxCx
                cyPct: window.activeBoxCy
                videoWidth: 1920
                videoHeight: 1080
                bottomOffset: tickerOverlay.shouldShow ? 46 : 0
            }

            NewsOverlay {
                id: newsOverlay
                z: 12

                active: window.breakingNewsEnabled && window.breakingNewsHeadline.length > 0
                newsStyle: window.breakingNewsStyle
                iconName: window.breakingNewsIcon
                newsSize: window.breakingNewsSize
                kicker: window.breakingNewsKicker
                headline: window.breakingNewsHeadline
                subline: window.breakingNewsSubline
                placement: overlayLayout.resolvedNewsPlacement
                hasTopRightPip: pipOverlay.shouldShow && pipOverlay.corner === "top-right"
                bottomOffset: tickerOverlay.shouldShow ? 46 : 0
                customMidY: overlayLayout.newsMidSlot.y
                customMidH: overlayLayout.newsMidSlot.h
            }

            PipOverlay {
                id: pipOverlay
                z: 8
                active: !!(window.activePipConfig && window.activePipConfig.enabled && window.activePipConfig.sourceStream)
                streamName: (window.activePipConfig && window.activePipConfig.sourceStream) ? window.activePipConfig.sourceStream : ""
                corner: overlayLayout.resolvedPipCorner
                sizePercent: (window.activePipConfig && window.activePipConfig.sizePercent) ? window.activePipConfig.sizePercent : 24
                label: (window.activePipConfig && window.activePipConfig.label) ? window.activePipConfig.label : ""
                bottomOffset: tickerOverlay.shouldShow ? 46 : 0
                customMidY: overlayLayout.pipMidSlot.y
                customMidH: overlayLayout.pipMidSlot.h
            }

            BioCardOverlay {
                id: bioCardOverlay
                z: 9
                active: !!(window.channelOverlays && window.channelOverlays.bio && window.channelOverlays.bio.enabled)
                corner: overlayLayout.resolvedBioCorner
                cadenceMinutes: (window.channelOverlays && window.channelOverlays.bio && window.channelOverlays.bio.cadenceMinutes !== undefined)
                    ? Number(window.channelOverlays.bio.cadenceMinutes) : 10
                showSeconds: (window.channelOverlays && window.channelOverlays.bio && window.channelOverlays.bio.showSeconds !== undefined)
                    ? Number(window.channelOverlays.bio.showSeconds) : 20
                slides: window.interleaveBioSlides(
                    (window.channelOverlays && window.channelOverlays.bio && window.channelOverlays.bio.slides)
                        ? window.channelOverlays.bio.slides : [],
                    sensors.statsSlides
                )
                bottomOffset: tickerOverlay.shouldShow ? 46 : 0
                customMidY: overlayLayout.bioMidSlot.y
                customMidH: overlayLayout.bioMidSlot.h
            }

            ActivityLogOverlay {
                id: activityLogOverlay
                z: 9
                active: !!(window.channelOverlays && window.channelOverlays.activity && window.channelOverlays.activity.enabled)
                corner: overlayLayout.resolvedActivityCorner
                maxItems: (window.channelOverlays && window.channelOverlays.activity && window.channelOverlays.activity.maxItems !== undefined)
                    ? Number(window.channelOverlays.activity.maxItems) : 4
                showHeader: (window.channelOverlays && window.channelOverlays.activity && window.channelOverlays.activity.showHeader !== undefined)
                    ? !!window.channelOverlays.activity.showHeader : true
                items: sensors.activityLog
                statusText: sensors.activityStatus
                bottomOffset: tickerOverlay.shouldShow ? 46 : 0
                customMidY: overlayLayout.activityMidSlot.y
                customMidH: overlayLayout.activityMidSlot.h
            }

            CountdownOverlay {
                id: countdownOverlay
                z: 9
                active: !!(window.channelOverlays && window.channelOverlays.countdown && window.channelOverlays.countdown.enabled)
                position: overlayLayout.resolvedCountdownPosition
                iconName: (window.channelOverlays && window.channelOverlays.countdown && window.channelOverlays.countdown.icon)
                    ? String(window.channelOverlays.countdown.icon) : "lettuce"
                label: (window.channelOverlays && window.channelOverlays.countdown && window.channelOverlays.countdown.label)
                    ? String(window.channelOverlays.countdown.label) : "Next Feeding"
                targetTime: (window.channelOverlays && window.channelOverlays.countdown && window.channelOverlays.countdown.targetTime)
                    ? String(window.channelOverlays.countdown.targetTime) : "16:30"
                bottomOffset: tickerOverlay.shouldShow ? 46 : 0
                customMidY: overlayLayout.countdownMidSlot.y
                customMidH: overlayLayout.countdownMidSlot.h
            }

            WatermarkOverlay {
                id: watermarkOverlay
                z: 9
                active: !!(window.channelOverlays && window.channelOverlays.watermark && window.channelOverlays.watermark.enabled)
                corner: overlayLayout.resolvedWatermarkCorner
                title: (window.channelOverlays && window.channelOverlays.watermark && window.channelOverlays.watermark.title)
                    ? String(window.channelOverlays.watermark.title) : "PICKLE CAM"
                subtitle: (window.channelOverlays && window.channelOverlays.watermark && window.channelOverlays.watermark.subtitle)
                    ? String(window.channelOverlays.watermark.subtitle) : "LIVE TORTOISE HABITAT"
                showStatus: (window.channelOverlays && window.channelOverlays.watermark && window.channelOverlays.watermark.showStatus !== undefined)
                    ? !!window.channelOverlays.watermark.showStatus : true
                activityStatus: sensors.activityStatus
                tortoiseInYard: sensors.tortoiseInYard
                uvOn: sensors.uvOn
                bottomOffset: tickerOverlay.shouldShow ? 46 : 0
                customMidY: overlayLayout.watermarkMidSlot.y
                customMidH: overlayLayout.watermarkMidSlot.h
            }

            TickerOverlay {
                id: tickerOverlay
                z: 14
                active: !!(window.channelOverlays && window.channelOverlays.ticker && window.channelOverlays.ticker.enabled)
                badge: (window.channelOverlays && window.channelOverlays.ticker && window.channelOverlays.ticker.badge)
                    ? String(window.channelOverlays.ticker.badge) : "PICKLE LIVE"
                speed: (window.channelOverlays && window.channelOverlays.ticker && window.channelOverlays.ticker.speed)
                    ? String(window.channelOverlays.ticker.speed) : "normal"
                items: (window.channelOverlays && window.channelOverlays.ticker && window.channelOverlays.ticker.items)
                    ? window.channelOverlays.ticker.items : []
            }

            PlcCornerHud {
                id: plcCornerHud
                z: 10

                visible: settings.showEnvironmentalOverlay
                corner: overlayLayout.resolvedHudCorner
                bottomOffset: tickerOverlay.shouldShow ? 46 : 0
                customMidY: overlayLayout.hudMidSlot.y
                customMidH: overlayLayout.hudMidSlot.h
                isYard: window.activeCameraIsYard
                showHeader: settings.showHudHeader
                showClock: settings.showTimeOverlay
                showYardTitleWeather: settings.showYardTitleWeather
                showYardForecast: settings.showYardForecast

                houseTemp: sensors.houseTemp
                hasHouseTemp: sensors.hasHouseTemp
                houseRh: sensors.houseHumidity
                hasHouseRh: sensors.hasHouseHumidity

                floorTemp: sensors.floorTemp
                hasFloorTemp: sensors.hasFloorTemp
                shellTemp: sensors.shellTemp
                hasShellTemp: sensors.hasShellTemp

                yardTemp: sensors.yardTemp
                hasYardTemp: sensors.hasYardTemp
                yardRh: sensors.yardHumidity
                hasYardRh: sensors.hasYardHumidity

                thermostatAction: sensors.thermostatAction
                preset: sensors.thermostatPreset
                targetLow: sensors.targetTempLow
                targetHigh: sensors.targetTempHigh
                fanOn: sensors.fanOn
                uvOn: sensors.uvOn
                weather: sensors.weatherCondition
                weatherRaw: sensors.weatherConditionRaw
                forecast3hCondition: sensors.forecast3hCondition
                forecast3hTemp: sensors.forecast3hTemp
                hasForecast3hTemp: sensors.hasForecast3hTemp
                hasForecast3h: sensors.hasForecast3h
                forecast6hCondition: sensors.forecast6hCondition
                forecast6hTemp: sensors.forecast6hTemp
                hasForecast6hTemp: sensors.hasForecast6hTemp
                hasForecast6h: sensors.hasForecast6h
            }

            Rectangle {
                id: warningPill
                visible: warningOverlay.text.length > 0
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: 32
                radius: 16
                color: "#CC0B0F17"
                border.color: "#88E76F6F"
                border.width: 2
                implicitWidth: warningOverlay.implicitWidth + 32
                implicitHeight: warningOverlay.implicitHeight + 16
                z: 20

                WarningOverlay {
                    id: warningOverlay
                    anchors.centerIn: parent
                    warningFontSize: 28
                    text: ""
                }
            }
        }
    }
}
