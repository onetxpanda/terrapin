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
    property bool enableTortoiseTag: true
    property bool restarting: false
    property string currentPipeline: ""
    readonly property int videoWidth: _player.videoWidth
    readonly property int videoHeight: _player.videoHeight
    readonly property double measuredFps: _player.measuredFps
    readonly property double decInFps: _player.decInFps
    readonly property double decOutFps: _player.decOutFps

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
        interval: 2500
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
        interval: 15000
        repeat: false
        onTriggered: {
            if (_root.isActive && !_player.playing) {
                console.log(`RemoteStreamView(${_root.streamName}) did not reach PLAYING in 15s; retrying`)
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

    readonly property bool matchesHouseBoxCamera: {
        if (!streamName || streamName.length === 0) return false
        var target = (sensors.houseBoxCamera || "tortoise_camera").toLowerCase()
        if (target.length === 0) return false
        var sn = streamName.toLowerCase()
        var gk = (go2rtc.groupKeyFor(streamName) || "").toLowerCase()
        return sn === target || gk === target || sn.indexOf(target) >= 0
    }

    readonly property bool matchesYardBoxCamera: {
        if (!streamName || streamName.length === 0) return false
        var target = (sensors.yardBoxCamera || "yard_camera").toLowerCase()
        if (target.length === 0) return false
        var sn = streamName.toLowerCase()
        var gk = (go2rtc.groupKeyFor(streamName) || "").toLowerCase()
        return sn === target || gk === target || sn.indexOf(target) >= 0
    }

    readonly property bool useHouseBoxHere: matchesHouseBoxCamera && sensors.hasHouseBox
    readonly property bool useYardBoxHere: !useHouseBoxHere && matchesYardBoxCamera && sensors.hasYardBox

    TortoiseTempOverlay {
        anchors.fill: parent
        z: 3
        // Shell Temp Tag is house-only (thermal camera is in the house); debug box works on house or yard.
        readonly property bool tagWanted: _root.useHouseBoxHere && settings.showTortoiseTag && sensors.hasShellTemp
        readonly property bool boxWanted: (_root.useHouseBoxHere || _root.useYardBoxHere) && settings.showTortoiseBox
        active: _root.enableTortoiseTag &&
                _root.isActive &&
                (tagWanted || boxWanted)
        showTag: tagWanted
        showBox: boxWanted
        x1Pct: _root.useHouseBoxHere ? sensors.houseBoxX1 : sensors.yardBoxX1
        y1Pct: _root.useHouseBoxHere ? sensors.houseBoxY1 : sensors.yardBoxY1
        x2Pct: _root.useHouseBoxHere ? sensors.houseBoxX2 : sensors.yardBoxX2
        y2Pct: _root.useHouseBoxHere ? sensors.houseBoxY2 : sensors.yardBoxY2
        cxPct: _root.useHouseBoxHere ? sensors.houseBoxCx : sensors.yardBoxCx
        cyPct: _root.useHouseBoxHere ? sensors.houseBoxCy : sensors.yardBoxCy
        shellTemp: sensors.shellTemp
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
