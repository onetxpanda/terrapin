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
import QtMultimedia 5.15
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Window 2.15
import QtQuick.Shapes 1.15

import Qt.labs.settings 1.0

import CameraItem 1.0
import CameraManager 1.0
import Notify 1.0
import ReTerminal 1.0
import RenderStream 1.0
import SensorTypes 1.0
import Sensors 1.0
import OpenWeather 1.0

ApplicationWindow {
    id: window
    visible: true

    property var breaking_news_states: [
        "",
        "breaking-news",
    ];

    function execLater(contextObject, delay, callback, args) {
        var timer = Qt.createQmlObject("import QtQml 2.15; Timer { }", contextObject);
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

        category: "homeassistant"

        property bool enabled: false
        property bool mdns: true
        property string heaterPowerEntity: ""
        property string heaterSwitchEntity: ""
        property string lightPowerEntity: ""
        property string lightSwitchEntity: ""
        property string temperatureEntity: ""
        property string humidityEntity: ""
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
        property string thermalImageAddress: ""
    }
    
    Settings {
        id: settings

        property bool notificationsEnabled: false
        property bool buzzerEnabled: false
        property bool showTimeOverlay: true
        property var lastSMSSent: 0
        property bool showEnvironmentalOverlay: false
        property bool showStatsOverlay: false

        property var breakingNewsBeginTime: 0

        property int temperatureMin: 65
        property int temperatureMax: 95

        property int humidityMin: 40
        property int humidityMax: 70

        property int lightPowerMin: 10
        property int lightPowerMax: 100

        property int heaterPowerMin: 60
        property int heaterPowerMax: 150
    }

    CameraManager {
        id: cameraManager
    }
    
    Component.onCompleted: function() {
        cameraManager.run()
        renderStream.run()
        sensors.run()
        video.restartVideo()
        openWeather.run()
    }

    Timer {
        interval: 100; 
        running: true; 
        repeat: true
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
                    reTerminal.setLed(ReTerminal.Led.StaRed, false);
                    reTerminal.setLed(ReTerminal.Led.Buzzer, false);
                    warningOverlay.text = ""
            }
        }
    }

    ReTerminal {
        id: reTerminal
    }

    Notify {
        id: notify
    }

    OpenWeather {
        id: openWeather
    }

    Sensors {
        id: sensors

        temperatureMin: settings.temperatureMin
        temperatureMax: settings.temperatureMax

        humidityMin: settings.humidityMin
        humidityMax: settings.humidityMax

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
            console.log(`Current camera changed: ${sensors.currentCamera}`)
            if (sensors.currentCamera == "Kitchen") {
                cameraSwitcher.currentIndex = 0
            }
            else if (sensors.currentCamera == "Inside Box") {
                cameraSwitcher.currentIndex = 1
            }
            else {
                cameraSwitcher.currentIndex = 2
            }
        }

        onConnectionStateChanged: function(connectionState) {
            switch (sensors.connectionState) {
                case SensorTypes.Connection.Connected:
                {
                    environmentalOverlay.valid = true;
                    break;
                }
                case SensorTypes.State.Disconnected:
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
                    var warningText = "Heater power low";
                    warningOverlay.text = warningText;
                    reTerminal.setLed(ReTerminal.Led.StaRed, true);
                    break;
                }
                case SensorTypes.State.High:
                {
                    var warningText = "Heater power high";
                    warningOverlay.text = warningText;
                    reTerminal.setLed(ReTerminal.Led.StaRed, true);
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
            cameraSwitcher.currentIndex = 0
        }
    }

    Shortcut {
        sequence: "S" // F2
        context: Qt.ApplicationShortcut
        onActivated: {
            cameraSwitcher.currentIndex = 1
        }
    }

    Shortcut {
        sequence: "D" // F3
        context: Qt.ApplicationShortcut
        onActivated: {
            cameraSwitcher.currentIndex = 2 
            //settings.showStatsOverlay = !settings.showStatsOverlay;
        }
    }

    Shortcut {
        sequence: "F" // F4
        context: Qt.ApplicationShortcut
        onActivated: {
            if (reTerminal.backlightLevel > 0) {
                reTerminal.backlightLevel = 0;
            }
            else {
                reTerminal.backlightLevel = 255
            }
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
        width: Screen.width < Screen.height ? window.height : window.width
        height: Screen.width < Screen.height ? window.width : window.height

        transform: Rotation {
            angle: Screen.width < Screen.height ? 90 : 0
            origin.x: window.width / 2
            origin.y: window.width / 2
        }

        Component.onCompleted: function() {
            if (Screen.width < Screen.height) {
                window.contentOrientation = Qt.LandscapeOrientation
            } else {
                window.contentOrientation = Qt.PrimaryOrientation
            }
        }

        Rectangle {
            id: settingsPopup
            width: rootObject.width
            height: rootObject.height
            anchors.centerIn: rootObject
            visible: false
            z: 10
            color: "black"

            SettingsWindow {
                id: settingsWindow
                anchors.fill: parent

                onClose: function() {
                    settingsPopup.visible = false
                }
            }
        }

        RenderStream {
            id: renderStream

            width: 1920
            height: 1080

            layer.enabled: true

            MouseArea {
                id: renderStreamTapArea

                anchors.fill: parent

                onPressAndHold: function(mouse) {
                    if (!settingsPopup.visible) { 
                        settingsPopup.visible = true
                    }
                }
            }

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

                CameraItem {
                    id: cameraItem

                    cameraManager: cameraManager
                    cameraIndex: 0

                    framerate: 30
                    aemode: CameraItem.ExposureMode.Normal
                    afmode: CameraItem.AutoFocusMode.Continuous
                    orientation: CameraItem.Orientation.Rotate180

                    StatsOverlay {
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 6
                        anchors.left: parent.left
                        anchors.leftMargin: 6
                        visible: settings.showStatsOverlay
                        measuredCameraFramerate: parent.measuredFramerate
                    }
                }

                CameraItem {
                    id: thermalCameraItem

                    cameraManager: cameraManager
                    cameraIndex: 1

                    framerate: 25

                    orientation: CameraItem.Orientation.Rotate0
                    forceRotate: false

                    StatsOverlay {
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 6
                        anchors.left: parent.left
                        anchors.leftMargin: 6
                        visible: settings.showStatsOverlay
                        measuredCameraFramerate: parent.measuredFramerate
                    }
                }

                Video {
                    id: video
                    //property string rtsp: "rtsp://localhost:8554/camera"
                    property string rtsp: "gst-pipeline: rtspsrc location=\"rtsp://localhost:8554/camera\" ! rtph264depay ! avdec_h264 ! autovideosink"
                    autoPlay: false
                    function restartVideo() {
                        video.source = ``;
                        video.source = `${rtsp}`;
                        video.seek(0)
                        video.play()
                    }
                    onErrorChanged: {
                        if (error == MediaPlayer.NoError) {
                            console.log(`Video.onNoError()`)
                        }
                        else if (error == MediaPlayer.ResourceError) {
                            console.log(`Video.onResourceError()`)
                        }
                        else if (error == MediaPlayer.FormatError) {
                            console.log(`Video.onFormatError()`)
                        }
                        else if (error == MediaPlayer.NetworkError) {
                            console.log(`Video.onNetworkError()`)
                        }
                        else if (error == MediaPlayer.AccessDenied) {
                            console.log(`Video.onAccessDenied()`)
                        }
                        else if (error == MediaPlayer.ServiceMissing) {
                            console.log(`Video.onServiceMissing()`)
                        }
                        else {
                            console.log(`Video.onErrorChanged: ${error}${errorString}`)
                        }
                    }
                    onStatusChanged: {
                        switch (status) {
                            case MediaPlayer.NoMedia:
                                console.log(`Video.onNoMedia()`)
                                break;
                            case MediaPlayer.Loading:
                                console.log(`Video.onLoading()`)
                                break;
                            case MediaPlayer.Buffered:
                                console.log(`Video.onBuffered()`)
                                break;
                            case MediaPlayer.UnknownStatus:
                                console.log(`Video.onUnknownStatus()`)
                                break;
                            case MediaPlayer.Loaded:
                                console.log(`Video.onLoaded()`)
                                break;
                            case MediaPlayer.Buffering:
                                console.log(`Video.onBuffering()`)
                                break;
                            case MediaPlayer.Stalled:
                                console.log(`Video.onStalled()`)
                                break;
                            case MediaPlayer.EndOfMedia:
                                console.log(`Video.onEndOfMedia()`)
                                break;
                            case MediaPlayer.InvalidMedia:
                                console.log(`Video.onInvalidMedia()`)
                                break;
                            default:
                                console.log(`Video.onStatusChanged: ${status}`)
                                break;  
                        }
                    }
                    onPlaying: {
                        console.log(`Video.onPlaying()`)
                    }
                    onStopped: {
                        console.log(`Video.onStopped()`)
                        execLater(video, 5000, function() {
                            console.log(`Restarting video stream`);
                            video.restartVideo();
                        });
                    }

                    Shape {
                        id: leftBlock
                        anchors.fill: video
                        
                        ShapePath {
                            fillColor: "black"
                            strokeColor: "black"
                            strokeWidth: 0
                            
                            // Starting from top-left corner and going clockwise
                            startX: 0
                            startY: 0

                            // Top right corner
                            PathLine { x: video.width; y: 0 }

                            // Bottom right corner
                            PathLine { x: video.width; y: video.height }

                            // Right side of bottom fence
                            PathLine { x: video.width - 500; y: video.height }

                            // Bend of right canopy leg
                            PathLine { x: video.width - 636; y: video.height / 2 }

                            // Top right of right canopy leg
                            PathLine { x: video.width - 672; y: (video.height / 4) - 12 }
                            
                            // Middle of canopy peak
                            PathLine { x: (video.width / 2) - 24 ; y: 112 }

                            // Top left of left canopy leg
                            PathLine { x: 664; y: (video.height / 4) - 12 }

                             // Bend of left canopy leg
                            PathLine { x: 636; y: video.height / 2 }
                            
                            // Left side of bottom fence
                            PathLine { x: 380; y: video.height }
                            
                            // Bottom left corner
                            PathLine { x: 0; y: video.height }
                            
                            // Back to start to close the shape
                            PathLine { x: 0; y: 0 }
                        }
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
                        if (cameraSwitcher.currentIndex == 0 ||
                            cameraSwitcher.currentIndex == 1) {
                            return sensors.temperature.toFixed(0)
                        }
                        else {
                            return openWeather.temperature.toFixed(0)
                        }
                    }
                    humidity: {
                        if (cameraSwitcher.currentIndex == 0 ||
                            cameraSwitcher.currentIndex == 1) {
                            return sensors.humidity.toFixed(0)
                        }
                        else {
                            return openWeather.humidity.toFixed(0)
                        }
                    }

                    temperatureState: {
                        if (cameraSwitcher.currentIndex == 0 ||
                            cameraSwitcher.currentIndex == 1) {
                            return sensors.temperatureState
                        }
                        else {
                            return openWeather.temperatureState
                        }
                    }
                    humidityState: {
                        if (cameraSwitcher.currentIndex == 0 ||
                            cameraSwitcher.currentIndex == 1) {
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
