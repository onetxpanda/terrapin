import QtQuick

Item {
    id: pipRoot

    property string streamName: ""
    property bool active: false
    property string corner: "top-right"
    property int sizePercent: 24
    property string label: ""

    readonly property bool shouldShow: active && streamName.length > 0
    visible: shouldShow

    readonly property real streamAspect: {
        if (pipStream.videoWidth > 0 && pipStream.videoHeight > 0) {
            var liveA = pipStream.videoWidth / pipStream.videoHeight
            if (liveA < 0.75) return 0.75
            if (liveA > 2.4) return 2.4
            return liveA
        }
        var _refresh = go2rtc.availableStreams
        var _refresh2 = go2rtc.filteredStreams
        if (!streamName || streamName.length === 0) {
            return 16.0 / 9.0
        }
        var info = go2rtc.streamInfo(streamName)
        var w = info && info.width ? Number(info.width) : 0
        var h = info && info.height ? Number(info.height) : 0
        if (w > 0 && h > 0) {
            var a = w / h
            if (a < 0.75) return 0.75
            if (a > 2.4) return 2.4
            return a
        }
        return 16.0 / 9.0
    }

    readonly property int edgeMargin: 32
    readonly property int clampedSize: Math.max(12, Math.min(50, sizePercent))

    width: Math.round((parent ? parent.width : 1920) * (clampedSize / 100.0))
    height: Math.round(width / streamAspect)

    x: (corner === "top-left" || corner === "bottom-left")
        ? edgeMargin
        : ((parent ? parent.width : 1920) - width - edgeMargin)
    y: (corner === "top-left" || corner === "top-right")
        ? edgeMargin
        : ((parent ? parent.height : 1080) - height - edgeMargin)

    // Drop shadow
    Rectangle {
        anchors.fill: frame
        anchors.topMargin: 10
        anchors.bottomMargin: -10
        radius: frame.radius + 3
        color: "#55000000"
    }

    Rectangle {
        id: frame
        anchors.fill: parent
        radius: 18
        color: "#E00B0F17"
        border.color: "#38FFFFFF"
        border.width: 3
        clip: true

        RemoteStreamView {
            id: pipStream
            anchors.fill: parent
            anchors.margins: 3
            streamName: pipRoot.shouldShow ? pipRoot.streamName : ""
            isActive: pipRoot.shouldShow
        }

        // Optional corner label pill
        Rectangle {
            visible: pipRoot.label.length > 0
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.margins: 12
            radius: 8
            color: "#B80B0F17"
            border.color: "#2EFFFFFF"
            border.width: 1
            implicitWidth: lblText.implicitWidth + 18
            implicitHeight: lblText.implicitHeight + 8
            z: 5

            Text {
                id: lblText
                anchors.centerIn: parent
                text: pipRoot.label.toUpperCase()
                color: "#F8FAFC"
                font.pixelSize: 18
                font.weight: Font.Bold
                font.letterSpacing: 0.8
            }
        }
    }
}
