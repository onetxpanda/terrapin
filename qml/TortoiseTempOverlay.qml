import QtQuick
import QtQuick.Layouts

Item {
    id: overlayRoot

    property bool active: false
    property bool showBox: false
    property real x1Pct: 0.0
    property real y1Pct: 0.0
    property real x2Pct: 0.0
    property real y2Pct: 0.0
    property real cxPct: 50.0
    property real cyPct: 50.0
    property real shellTemp: 0.0
    property int videoWidth: 0
    property int videoHeight: 0

    visible: opacity > 0.01
    opacity: active ? 1.0 : 0.0
    clip: true

    Behavior on opacity {
        NumberAnimation { duration: 260; easing.type: Easing.OutCubic }
    }

    readonly property real videoAspect: (videoWidth > 0 && videoHeight > 0)
        ? (videoWidth / videoHeight)
        : (width > 0 && height > 0 ? (width / height) : (16.0 / 9.0))
    readonly property real itemAspect: (height > 0) ? (width / height) : videoAspect

    readonly property real paintW: (itemAspect > videoAspect) ? (height * videoAspect) : width
    readonly property real paintH: (itemAspect > videoAspect) ? height : (width / videoAspect)
    readonly property real paintX: (width - paintW) * 0.5
    readonly property real paintY: (height - paintH) * 0.5

    function clampPct(v) { return Math.max(0.0, Math.min(100.0, v)) }

    property real px1: paintX + paintW * (clampPct(x1Pct) / 100.0)
    property real py1: paintY + paintH * (clampPct(y1Pct) / 100.0)
    property real px2: paintX + paintW * (clampPct(x2Pct) / 100.0)
    property real py2: paintY + paintH * (clampPct(y2Pct) / 100.0)
    property real pcx: paintX + paintW * (clampPct(cxPct) / 100.0)
    property real pcy: paintY + paintH * (clampPct(cyPct) / 100.0)

    Behavior on px1 { NumberAnimation { duration: 400; easing.type: Easing.OutCubic } }
    Behavior on py1 { NumberAnimation { duration: 400; easing.type: Easing.OutCubic } }
    Behavior on px2 { NumberAnimation { duration: 400; easing.type: Easing.OutCubic } }
    Behavior on py2 { NumberAnimation { duration: 400; easing.type: Easing.OutCubic } }
    Behavior on pcx { NumberAnimation { duration: 400; easing.type: Easing.OutCubic } }
    Behavior on pcy { NumberAnimation { duration: 400; easing.type: Easing.OutCubic } }

    readonly property real boxW: Math.max(0.0, px2 - px1)
    readonly property real boxH: Math.max(0.0, py2 - py1)

    // Optional subtle bounding-box corner brackets
    Item {
        id: bboxItem
        visible: overlayRoot.showBox && overlayRoot.boxW > 8 && overlayRoot.boxH > 8
        x: Math.round(overlayRoot.px1)
        y: Math.round(overlayRoot.py1)
        width: Math.round(overlayRoot.boxW)
        height: Math.round(overlayRoot.boxH)

        readonly property int arm: Math.max(14, Math.min(28, Math.round(Math.min(width, height) * 0.16)))
        readonly property int thick: 3
        readonly property color col: "#88FFFFFF"

        // Top-left
        Rectangle { x: 0; y: 0; width: bboxItem.arm; height: bboxItem.thick; radius: 1.5; color: bboxItem.col }
        Rectangle { x: 0; y: 0; width: bboxItem.thick; height: bboxItem.arm; radius: 1.5; color: bboxItem.col }
        // Top-right
        Rectangle { x: bboxItem.width - bboxItem.arm; y: 0; width: bboxItem.arm; height: bboxItem.thick; radius: 1.5; color: bboxItem.col }
        Rectangle { x: bboxItem.width - bboxItem.thick; y: 0; width: bboxItem.thick; height: bboxItem.arm; radius: 1.5; color: bboxItem.col }
        // Bottom-left
        Rectangle { x: 0; y: bboxItem.height - bboxItem.thick; width: bboxItem.arm; height: bboxItem.thick; radius: 1.5; color: bboxItem.col }
        Rectangle { x: 0; y: bboxItem.height - bboxItem.arm; width: bboxItem.thick; height: bboxItem.arm; radius: 1.5; color: bboxItem.col }
        // Bottom-right
        Rectangle { x: bboxItem.width - bboxItem.arm; y: bboxItem.height - bboxItem.thick; width: bboxItem.arm; height: bboxItem.thick; radius: 1.5; color: bboxItem.col }
        Rectangle { x: bboxItem.width - bboxItem.thick; y: bboxItem.height - bboxItem.arm; width: bboxItem.thick; height: bboxItem.arm; radius: 1.5; color: bboxItem.col }
    }

    // Placement logic: anchor centered on cx above y1 (flip below y2 if near top edge)
    readonly property int stemGap: 18
    readonly property int edgePad: 28
    readonly property bool placeBelow: (overlayRoot.py1 - pillCard.height - stemGap) < (overlayRoot.paintY + edgePad)
    readonly property real anchorX: overlayRoot.pcx
    readonly property real anchorY: placeBelow
        ? (overlayRoot.boxH > 8 ? overlayRoot.py2 : overlayRoot.pcy)
        : (overlayRoot.boxH > 8 ? overlayRoot.py1 : overlayRoot.pcy)

    readonly property real pillX: Math.max(overlayRoot.paintX + edgePad,
        Math.min(overlayRoot.paintX + overlayRoot.paintW - pillCard.width - edgePad,
                 Math.round(anchorX - pillCard.width * 0.5)))
    readonly property real pillY: Math.max(overlayRoot.paintY + edgePad,
        Math.min(overlayRoot.paintY + overlayRoot.paintH - pillCard.height - edgePad,
                 Math.round(placeBelow ? (anchorY + stemGap) : (anchorY - pillCard.height - stemGap))))

    // Subtle leader stem from pill to anchor point on Pickle's box
    Rectangle {
        width: 2
        radius: 1
        color: "#55FFFFFF"
        x: Math.round(overlayRoot.anchorX - 1)
        y: Math.round(overlayRoot.placeBelow ? overlayRoot.anchorY : (overlayRoot.pillY + pillCard.height))
        height: Math.max(0, Math.round(overlayRoot.placeBelow
            ? (overlayRoot.pillY - overlayRoot.anchorY)
            : (overlayRoot.anchorY - (overlayRoot.pillY + pillCard.height))))
        visible: height >= 4 && overlayRoot.anchorX >= overlayRoot.pillX + 10 && overlayRoot.anchorX <= overlayRoot.pillX + pillCard.width - 10
    }

    // Anchor target dot at (cx, y1) or (cx, y2)
    Rectangle {
        width: 14
        height: 14
        radius: 7
        color: "#38FFFFFF"
        x: Math.round(overlayRoot.anchorX - 7)
        y: Math.round(overlayRoot.anchorY - 7)
    }
    Rectangle {
        width: 8
        height: 8
        radius: 4
        color: "#FFFFFF"
        border.color: "#0B0F17"
        border.width: 1.5
        x: Math.round(overlayRoot.anchorX - 4)
        y: Math.round(overlayRoot.anchorY - 4)
    }

    // Soft drop shadow behind pill (matching PlcCornerHud / PipOverlay)
    Rectangle {
        x: pillCard.x
        y: pillCard.y + 8
        width: pillCard.width
        height: pillCard.height
        radius: pillCard.radius + 2
        color: "#48000000"
    }

    // Variant-A frosted-glass shell temperature callout pill
    Rectangle {
        id: pillCard
        x: overlayRoot.pillX
        y: overlayRoot.pillY
        radius: 16
        color: "#C20B0F17"
        border.color: "#22FFFFFF"
        border.width: 2
        implicitWidth: pillRow.implicitWidth + 28
        implicitHeight: pillRow.implicitHeight + 14
        width: implicitWidth
        height: implicitHeight

        RowLayout {
            id: pillRow
            anchors.centerIn: parent
            spacing: 9

            Rectangle {
                width: 10
                height: 10
                radius: 5
                color: "#F59E0B"
                Layout.alignment: Qt.AlignVCenter
            }

            Text {
                text: Number(overlayRoot.shellTemp).toFixed(1) + "°F"
                color: "#FFFFFF"
                font.pixelSize: 28
                font.weight: Font.ExtraBold
                font.letterSpacing: -0.3
            }
        }
    }
}
