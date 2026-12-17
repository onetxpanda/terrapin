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
import OpenWeather 1.0

ApplicationWindow {
    id: window
    visible: true
    width: headlessMode ? 1280 : Screen.width
    height: headlessMode ? 720 : Screen.height

    property var breaking_news_states: [
        "",
        "breaking-news",
    ];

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
            sensors.notifyCameraSelected(list[idx].title)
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

    onActiveCamerasChanged: syncHaCameraOptions()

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
        property string messageEntity: ""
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
        property bool showEnvironmentalOverlay: false
        property bool showStatsOverlay: false
        property bool localCamera0Enabled: true
        property bool localCamera1Enabled: true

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
        openWeather.run()

        //kitchenCameraItem.run()
        //insideBoxCameraItem.run()
        //yardCameraItem.run()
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

    OpenWeather {
        id: openWeather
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

        onCurrentMessageChanged: function(currentMessage) {
            if (sensors.currentMessage == " ") {
                renderStream.state = window.breaking_news_states[0];
            }
            else {
                renderStream.state = window.breaking_news_states[1];
            }
            newsOverlay.headline = sensors.currentMessage
        }

        onCurrentCameraChanged: function(currentCamera) {
            var name = sensors.currentCamera.toLowerCase()
            var remoteIdx = -1
            for (var i = 0; i < go2rtc.activeStreams.length; i++) {
                if (go2rtc.activeStreams[i].toLowerCase() === name) {
                    remoteIdx = i
                    break
                }
            }
            if (remoteIdx >= 0) {
                window.selectCameraIndex(localCameraRepeater.count + remoteIdx)
            }
            else if (sensors.currentCamera == "Kitchen") {
                window.selectCameraIndex(0)
            }
            else if (sensors.currentCamera == "Inside Box") {
                window.selectCameraIndex(1)
            }
            else {
                window.selectCameraIndex(2)
            }
        }

        onConnectionStateChanged: function(connectionState) {
            switch (sensors.connectionState) {
                case SensorTypes.Connection.Connected:
                {
                    environmentalOverlay.valid = true;
                    break;
                }
                case SensorTypes.Connection.Disconnected:
                {
                    environmentalOverlay.valid = false;
                    var warningText = "Disconnected";
                    warningOverlay.text = warningText;
                    reTerminal.setLed(ReTerminal.Led.StaRed, true);
                    break;
                }
                default: {
                    environmentalOverlay.valid = false;
                    break;
                }
            }
        }

        onCameraSelectRequested: function(cameraTitle) {
            var list = window.activeCameras
            for (var i = 0; i < list.length; i++) {
                if (list[i].title === cameraTitle || list[i].name === cameraTitle) {
                    if (cameraSwitcher.currentIndex !== i) {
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

            states: [
                State {
                    name: "breaking-news"
                    PropertyChanges { 
                        target: timeOverlay
                        visible: false
                    }
                    PropertyChanges { 
                        target: newsOverlay
                        visible: true
                    }
                }
            ]
            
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

            NewsOverlay {
                id: newsOverlay

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom

                visible: false
            }

            Rectangle {
                id: blurRect
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: 64
                color: "#AA000000"

                TimeOverlay {
                    id: timeOverlay

                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom

                    visible: settings.showTimeOverlay

                    timeFontSize: 36
                    z: 10
                }

                WarningOverlay {
                    id: warningOverlay

                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.leftMargin: 240
                    anchors.bottom: parent.bottom

                    warningFontSize: 36

                    text: ""
                    z: 20
                }

                EnvironmentalOverlay {
                    id: environmentalOverlay

                    anchors.top: parent.top
                    anchors.right: parent.right

                    visible: settings.showEnvironmentalOverlay

                    environmentalFontSize: 36

                    showHeater: cameraSwitcher.currentIndex == 1
                    showLight: cameraSwitcher.currentIndex == 0

                    temperature: {
                        if (cameraSwitcher.currentIndex == 0) {
                            return sensors.indoorTemperature.toFixed(0)
                        }
                        else if (cameraSwitcher.currentIndex == 1) {
                            return sensors.temperature.toFixed(0)
                        }
                        else {
                            return openWeather.temperature.toFixed(0)
                        }
                    }
                    humidity: {
                        if (cameraSwitcher.currentIndex == 0) {
                            return sensors.indoorHumidity.toFixed(0)
                        }
                        else if (cameraSwitcher.currentIndex == 1) {
                            return sensors.humidity.toFixed(0)
                        }
                        else {
                            return openWeather.humidity.toFixed(0)
                        }
                    }

                    temperatureState: {
                        if (cameraSwitcher.currentIndex == 0) {
                            return sensors.indoorTemperatureState
                        }
                        else if (cameraSwitcher.currentIndex == 1) {
                            return sensors.temperatureState
                        }
                        else {
                            return openWeather.temperatureState
                        }
                    }
                    humidityState: {
                        if (cameraSwitcher.currentIndex == 0) {
                            return sensors.indoorHumidityState
                        }
                        else if (cameraSwitcher.currentIndex == 1) {
                            return sensors.humidityState
                        }
                        else {
                            return openWeather.humidityState
                        }
                    }
                    heaterPowerState: {
                        sensors.heaterPowerState
                    }
                    lightPowerState: {
                        sensors.lightPowerState
                    }
                    humidifierState: {
                        sensors.humidifierState
                    }
                    //uvState: sensors.uvState
                }
            }
        }
    }
}
