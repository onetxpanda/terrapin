import QtQuick
import QtQuick.Layouts

import org.freedesktop.gstreamer.Qt6GLVideoItem
import GSTCameraItem 1.0

Item {
    id: _root
    Layout.fillWidth: true
    Layout.fillHeight: true

    property string streamName: ""
    property bool isActive: false
    property bool enableReticle: true
    property bool restarting: false
    property string currentPipeline: ""
    readonly property int videoWidth: _player.videoWidth
    readonly property int videoHeight: _player.videoHeight

    function startStream(force) {
        if (!isActive || streamName.length === 0) {
            return
        }
        var desired = go2rtc.rtspPipelineFor(streamName)
        if (!force && _player.active && _player.pipelineDescription === desired) {
            return
        }
        restarting = true
        restartTimer.stop()
        startupWatchdog.restart()
        currentPipeline = desired
        if (_player.active && _player.pipelineDescription !== currentPipeline) {
            _player.pipelineDescription = currentPipeline
        } else {
            _player.pipelineDescription = currentPipeline
            _player.start()
        }
        restarting = false
    }

    function stopStream() {
        restarting = true
        restartTimer.stop()
        startupWatchdog.stop()
        _player.stop()
        currentPipeline = ""
        restarting = false
    }

    Connections {
        target: go2rtc
        function onCameraGroupsChanged() {
            if (_root.isActive && !_root.restarting && _root.streamName.length > 0) {
                var desired = go2rtc.rtspPipelineFor(_root.streamName)
                if (desired !== _root.currentPipeline) {
                    _root.startStream()
                }
            }
        }
    }

    onIsActiveChanged: {
        if (isActive) {
            startStream()
        } else {
            stopStream()
        }
    }

    onStreamNameChanged: {
        if (isActive) {
            startStream()
        }
    }

    Component.onCompleted: {
        if (isActive) {
            startStream()
        }
    }

    Component.onDestruction: {
        stopStream()
    }

    Timer {
        id: restartTimer
        interval: 5000
        repeat: false
        onTriggered: {
            if (_root.isActive) {
                console.log(`Restarting remote stream: ${_root.streamName}`)
                _root.startStream(true)
            }
        }
    }

    Timer {
        id: startupWatchdog
        interval: 8000
        repeat: false
        onTriggered: {
            if (_root.isActive && !_player.playing) {
                console.log(`RemoteStreamView(${_root.streamName}) did not reach PLAYING in 8s; retrying`)
                _root.startStream(true)
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "black"
    }

    GstGLQt6VideoItem {
        id: _video
        anchors.fill: parent
    }

    GSTCameraItem {
        id: _player
        videoItem: _video

        onStreamError: function(message) {
            console.log(`RemoteStreamView(${_root.streamName}) error: ${message}`)
            if (_root.isActive && !_root.restarting) {
                restartTimer.restart()
            }
        }

        onStreamEos: {
            if (_root.isActive && !_root.restarting) {
                restartTimer.restart()
            }
        }

        onPlayingChanged: {
            if (playing) {
                restartTimer.stop()
                startupWatchdog.stop()
            }
        }
    }

    ThermalReticleOverlay {
        anchors.fill: parent
        z: 3
        compact: false
        active: _root.enableReticle &&
                _root.isActive &&
                _root.streamName.toLowerCase().indexOf("thermal") >= 0 &&
                settings.showThermalReticle &&
                sensors.hasThermalPosition
        xPct: sensors.thermalPosX
        yPct: sensors.thermalPosY
        shellTemp: sensors.shellTemp
        hasShellTemp: sensors.hasShellTemp
        videoWidth: _root.videoWidth
        videoHeight: _root.videoHeight
    }

    PrivacyMaskOverlay {
        anchors.fill: parent
        cameraKey: go2rtc.groupKeyFor(_root.streamName)
        peek: (maskEditorLoader.item !== null && maskEditorLoader.item.visible && maskEditorLoader.item.cameraKey === go2rtc.groupKeyFor(_root.streamName) && maskEditorLoader.item.peek) ||
              (window.webMaskPeekKey === go2rtc.groupKeyFor(_root.streamName))
    }
}
