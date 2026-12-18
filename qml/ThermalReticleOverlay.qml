import QtQuick

Item {
    id: reticleRoot

    property bool active: false
    property real xPct: 50.0
    property real yPct: 50.0
    property real shellTemp: 0.0
    property bool hasShellTemp: false
    property bool compact: true
    property int videoWidth: 0
    property int videoHeight: 0

    visible: opacity > 0.01
    opacity: active ? 1.0 : 0.0
    clip: true

    Behavior on opacity {
        NumberAnimation { duration: 250; easing.type: Easing.OutCubic }
    }

    readonly property real videoAspect: (videoWidth > 0 && videoHeight > 0)
        ? (videoWidth / videoHeight)
        : (width > 0 && height > 0 ? (width / height) : (4.0 / 3.0))
    readonly property real itemAspect: (height > 0) ? (width / height) : videoAspect

    readonly property real paintW: (itemAspect > videoAspect) ? (height * videoAspect) : width
    readonly property real paintH: (itemAspect > videoAspect) ? height : (width / videoAspect)
    readonly property real paintX: (width - paintW) * 0.5
    readonly property real paintY: (height - paintH) * 0.5

    readonly property real clampedX: Math.max(0.0, Math.min(100.0, xPct))
    readonly property real clampedY: Math.max(0.0, Math.min(100.0, yPct))

    property real targetX: paintX + paintW * (clampedX / 100.0)
    property real targetY: paintY + paintH * (clampedY / 100.0)

    Behavior on targetX {
        NumberAnimation { duration: 350; easing.type: Easing.OutCubic }
    }
    Behavior on targetY {
        NumberAnimation { duration: 350; easing.type: Easing.OutCubic }
    }

    readonly property int ringSize: compact ? 30 : 54
    readonly property int tickLen: compact ? 7 : 12

    // Crosshair target marker
    Item {
        id: marker
        width: reticleRoot.ringSize + reticleRoot.tickLen * 2
        height: width
        x: Math.round(reticleRoot.targetX - width * 0.5)
        y: Math.round(reticleRoot.targetY - height * 0.5)

        // Outer dark halo for legibility over bright white/yellow Ironbow pixels
        Rectangle {
            anchors.centerIn: parent
            width: reticleRoot.ringSize + 4
            height: width
            radius: width * 0.5
            color: "transparent"
            border.color: "#B30B0F17"
            border.width: reticleRoot.compact ? 4 : 6
        }

        // Crisp warm-amber reticle ring
        Rectangle {
            anchors.centerIn: parent
            width: reticleRoot.ringSize
            height: width
            radius: width * 0.5
            color: "#1AFDE68A"
            border.color: "#FDE68A"
            border.width: reticleRoot.compact ? 2 : 3
        }

        // 4 cardinal ticks (top, bottom, left, right)
        Rectangle {
            width: reticleRoot.compact ? 2 : 3
            height: reticleRoot.tickLen
            radius: 1
            color: "#FDE68A"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
        }
        Rectangle {
            width: reticleRoot.compact ? 2 : 3
            height: reticleRoot.tickLen
            radius: 1
            color: "#FDE68A"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
        }
        Rectangle {
            width: reticleRoot.tickLen
            height: reticleRoot.compact ? 2 : 3
            radius: 1
            color: "#FDE68A"
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
        }
        Rectangle {
            width: reticleRoot.tickLen
            height: reticleRoot.compact ? 2 : 3
            radius: 1
            color: "#FDE68A"
            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
        }

        // Center pinpoint dot
        Rectangle {
            anchors.centerIn: parent
            width: reticleRoot.compact ? 4 : 6
            height: width
            radius: width * 0.5
            color: "#FFFFFF"
            border.color: "#0B0F17"
            border.width: 1
        }
    }

    // Floating frosted-glass shell temperature callout pill (only when strictly valid)
    Rectangle {
        id: tempPill
        visible: reticleRoot.hasShellTemp
        radius: reticleRoot.compact ? 9 : 14
        color: "#D90B0F17"
        border.color: "#99FDE68A"
        border.width: reticleRoot.compact ? 1.5 : 2
        implicitWidth: pillText.implicitWidth + (reticleRoot.compact ? 14 : 24)
        implicitHeight: pillText.implicitHeight + (reticleRoot.compact ? 6 : 12)

        readonly property int gap: reticleRoot.compact ? 8 : 14
        readonly property int margin: reticleRoot.compact ? 6 : 18
        readonly property bool placeLeft: reticleRoot.clampedX > 62.0
        readonly property bool placeBelow: reticleRoot.clampedY < 26.0

        readonly property real rawX: placeLeft
            ? (reticleRoot.targetX - reticleRoot.ringSize * 0.5 - gap - width)
            : (reticleRoot.targetX + reticleRoot.ringSize * 0.5 + gap)
        readonly property real rawY: placeBelow
            ? (reticleRoot.targetY + reticleRoot.ringSize * 0.5 + gap * 0.5)
            : (reticleRoot.targetY - height * 0.5)

        x: Math.max(reticleRoot.paintX + margin,
                    Math.min(reticleRoot.paintX + reticleRoot.paintW - width - margin, Math.round(rawX)))
        y: Math.max(reticleRoot.paintY + margin,
                    Math.min(reticleRoot.paintY + reticleRoot.paintH - height - margin, Math.round(rawY)))

        Text {
            id: pillText
            anchors.centerIn: parent
            text: Number(reticleRoot.shellTemp).toFixed(1) + "°F"
            color: "#FDE68A"
            font.pixelSize: reticleRoot.compact ? 15 : 24
            font.weight: Font.Bold
        }
    }
}
