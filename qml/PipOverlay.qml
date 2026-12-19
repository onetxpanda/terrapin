import QtQuick
import QtQuick.Layouts

Item {
    id: pipRoot

    property string streamName: ""
    property bool active: false
    property string corner: "top-right" // top-left | top-center | top-right | mid-left | mid-right | bottom-left | bottom-center | bottom-right
    property int sizePercent: 24
    property string label: ""
    property int bottomOffset: 0
    property real customMidY: -1
    property real customMidH: -1

    readonly property bool isMid: corner === "mid-left" || corner === "mid-right"
    readonly property real naturalHeight: card.implicitHeight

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
    readonly property int cardPad: 16
    readonly property int videoRadius: 14
    readonly property int clampedSize: Math.max(12, Math.min(60, sizePercent))
    readonly property bool hasHeader: label.length > 0

    readonly property real parentW: parent ? parent.width : 1920
    readonly property real parentH: parent ? parent.height : 1080

    // Snap standard S/M/L presets to exact grid widths (420 / 545 / 760) to align flush with HUD & cards
    width: clampedSize === 22 ? 420
         : (clampedSize === 28 ? 545
         : (clampedSize === 40 ? 760
         : Math.round(parentW * (clampedSize / 100.0))))
    readonly property int videoBoxWidth: Math.max(64, width - (cardPad * 2))
    readonly property int videoBoxHeight: Math.round(videoBoxWidth / streamAspect)
    height: (isMid && customMidH > 0) ? Math.round(customMidH) : card.implicitHeight

    x: {
        if (corner === "top-left" || corner === "mid-left" || corner === "bottom-left") return edgeMargin
        if (corner === "top-center" || corner === "bottom-center") return Math.round((parentW - width) * 0.5)
        return Math.round(parentW - width - edgeMargin)
    }
    y: {
        if (corner === "top-left" || corner === "top-center" || corner === "top-right") return edgeMargin
        if (corner === "mid-left" || corner === "mid-right") {
            return customMidY >= 0 ? Math.round(customMidY) : Math.round((parentH - bottomOffset - height) * 0.5)
        }
        return Math.round(parentH - height - edgeMargin - bottomOffset)
    }

    Behavior on x { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on y { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on height { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }

    // Soft drop shadow matching PlcCornerHud
    Rectangle {
        anchors.fill: card
        anchors.topMargin: 10
        anchors.bottomMargin: -10
        radius: card.radius + 4
        color: "#48000000"
    }

    // Frosted dark glass card matching Variant A PlcCornerHud
    Rectangle {
        id: card
        width: parent.width
        implicitHeight: cardCol.implicitHeight + (pipRoot.cardPad * 2)
        height: pipRoot.height
        radius: 25
        color: "#C20B0F17"
        border.color: "#22FFFFFF"
        border.width: 2
        clip: true

        ColumnLayout {
            id: cardCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: (pipRoot.isMid && pipRoot.customMidH > 0) ? parent.bottom : undefined
            anchors.margins: pipRoot.cardPad
            spacing: 0

            // Optional Variant A-style header row when a label is set
            RowLayout {
                visible: pipRoot.hasHeader
                Layout.fillWidth: true
                spacing: 8

                Text {
                    Layout.fillWidth: true
                    text: pipRoot.label.toUpperCase()
                    color: "#FFFFFF"
                    font.pixelSize: 22
                    font.weight: Font.Bold
                    font.letterSpacing: 0.6
                    elide: Text.ElideRight
                }

                Rectangle {
                    width: 10
                    height: 10
                    radius: 5
                    color: "#4CD4A4"
                    opacity: 0.9
                }
            }

            Rectangle {
                visible: pipRoot.hasHeader
                Layout.fillWidth: true
                Layout.topMargin: 10
                Layout.bottomMargin: 12
                height: 2
                color: "#1AFFFFFF"
            }

            // Rounded video viewport
            Item {
                id: videoViewport
                Layout.fillWidth: true
                Layout.fillHeight: pipRoot.isMid && pipRoot.customMidH > 0
                implicitWidth: pipRoot.videoBoxWidth
                implicitHeight: pipRoot.videoBoxHeight
                Layout.preferredHeight: (pipRoot.isMid && pipRoot.customMidH > 0) ? -1 : pipRoot.videoBoxHeight

                RemoteStreamView {
                    id: pipStream
                    anchors.fill: parent
                    streamName: pipRoot.shouldShow ? pipRoot.streamName : ""
                    isActive: pipRoot.shouldShow
                    enableTortoiseTag: false
                }

                // Smooth rounded-corner bezel cutout + subtle inner hairline
                // (QtQuick clip:true is rectangular only; this masks the 4 outer corner triangles cleanly)
                Canvas {
                    id: cornerMask
                    anchors.fill: parent
                    z: 4
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()

                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.reset()
                        var w = width
                        var h = height
                        var r = Math.min(pipRoot.videoRadius, w / 2, h / 2)
                        ctx.clearRect(0, 0, w, h)

                        function roundedRectPath(x, y, rw, rh, rad) {
                            ctx.moveTo(x + rad, y)
                            ctx.lineTo(x + rw - rad, y)
                            ctx.arcTo(x + rw, y, x + rw, y + rad, rad)
                            ctx.lineTo(x + rw, y + rh - rad)
                            ctx.arcTo(x + rw, y + rh, x + rw - rad, y + rh, rad)
                            ctx.lineTo(x + rad, y + rh)
                            ctx.arcTo(x, y + rh, x, y + rh - rad, rad)
                            ctx.lineTo(x, y + rad)
                            ctx.arcTo(x, y, x + rad, y, rad)
                            ctx.closePath()
                        }

                        // Mask each of the 4 outer corner triangles (nonzero-safe in QtQuick Context2D)
                        ctx.fillStyle = "rgba(11, 15, 23, 0.86)"

                        // Top-left
                        ctx.beginPath()
                        ctx.moveTo(0, 0)
                        ctx.lineTo(r + 1, 0)
                        ctx.arcTo(0, 0, 0, r + 1, r)
                        ctx.closePath()
                        ctx.fill()

                        // Top-right
                        ctx.beginPath()
                        ctx.moveTo(w, 0)
                        ctx.lineTo(w, r + 1)
                        ctx.arcTo(w, 0, w - r - 1, 0, r)
                        ctx.closePath()
                        ctx.fill()

                        // Bottom-right
                        ctx.beginPath()
                        ctx.moveTo(w, h)
                        ctx.lineTo(w - r - 1, h)
                        ctx.arcTo(w, h, w, h - r - 1, r)
                        ctx.closePath()
                        ctx.fill()

                        // Bottom-left
                        ctx.beginPath()
                        ctx.moveTo(0, h)
                        ctx.lineTo(0, h - r - 1)
                        ctx.arcTo(0, h, r + 1, h, r)
                        ctx.closePath()
                        ctx.fill()

                        // Crisp inner rounded border matching glass aesthetic
                        ctx.beginPath()
                        roundedRectPath(1, 1, w - 2, h - 2, r)
                        ctx.strokeStyle = "rgba(255, 255, 255, 0.16)"
                        ctx.lineWidth = 2
                        ctx.stroke()
                    }
                }
            }
        }
    }
}
