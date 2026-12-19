import QtQuick

Item {
    id: tickerRoot

    property bool active: false
    property string badge: "PICKLE LIVE"
    property string speed: "normal" // "slow" | "normal" | "fast"
    property var items: []

    readonly property int barHeight: 46
    readonly property bool shouldShow: active && joinedTrackText.length > 0
    readonly property int activeHeight: shouldShow ? barHeight : 0

    readonly property string joinedTrackText: {
        var list = items || []
        var parts = []
        for (var i = 0; i < list.length; ++i) {
            var s = String(list[i] || "").trim()
            if (s.length > 0) parts.push(s)
        }
        if (parts.length === 0) return ""
        return parts.join("   \u2022   ") + "   \u2022   "
    }

    readonly property real pixelsPerSecond: speed === "slow" ? 54.0 : (speed === "fast" ? 118.0 : 82.0)

    anchors.left: parent ? parent.left : undefined
    anchors.right: parent ? parent.right : undefined
    anchors.bottom: parent ? parent.bottom : undefined
    height: barHeight

    visible: opacity > 0.01
    opacity: shouldShow ? 1.0 : 0.0

    Behavior on opacity {
        NumberAnimation { duration: 260; easing.type: Easing.OutCubic }
    }

    // Translucent dark-glass bottom ribbon matching Terrapin HUD palette
    Rectangle {
        anchors.fill: parent
        color: "#D80B0F17"

        // Crisp top hairline divider
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 2
            color: "#24FFFFFF"
        }

        // Left lead badge pill
        Rectangle {
            id: badgeBox
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.topMargin: 2
            width: badgeRow.implicitWidth + 36
            z: 3
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#15803D" }
                GradientStop { position: 1.0; color: "#0F766E" }
            }

            Row {
                id: badgeRow
                anchors.centerIn: parent
                spacing: 10

                Rectangle {
                    width: 8
                    height: 8
                    radius: 4
                    anchors.verticalCenter: parent.verticalCenter
                    color: "#86EFAC"
                }

                Text {
                    text: (tickerRoot.badge || "PICKLE LIVE").toUpperCase()
                    color: "#FFFFFF"
                    font.pixelSize: 17
                    font.weight: Font.Bold
                    font.letterSpacing: 1.1
                    anchors.verticalCenter: parent.verticalCenter
                }
            }

            // Subtle right separator sheen
            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 2
                color: "#38FFFFFF"
            }
        }

        // Clipped smooth-scrolling marquee track
        Item {
            id: marqueeClip
            anchors.left: badgeBox.right
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            clip: true

            readonly property real unitW: Math.max(1, copyA.implicitWidth)
            readonly property int animDuration: Math.max(4000, Math.round((unitW / tickerRoot.pixelsPerSecond) * 1000))

            onUnitWChanged: if (tickerRoot.shouldShow && unitW > 10) marqueeAnim.restart()
            onAnimDurationChanged: if (tickerRoot.shouldShow && unitW > 10) marqueeAnim.restart()

            Row {
                id: trackRow
                anchors.verticalCenter: parent.verticalCenter
                spacing: 0
                x: 0

                Text {
                    id: copyA
                    text: tickerRoot.joinedTrackText
                    color: "#E2E8F0"
                    font.pixelSize: 19
                    font.weight: Font.Medium
                    font.letterSpacing: 0.2
                }
                Text {
                    text: tickerRoot.joinedTrackText
                    color: "#E2E8F0"
                    font.pixelSize: 19
                    font.weight: Font.Medium
                    font.letterSpacing: 0.2
                }
                Text {
                    text: tickerRoot.joinedTrackText
                    color: "#E2E8F0"
                    font.pixelSize: 19
                    font.weight: Font.Medium
                    font.letterSpacing: 0.2
                }

                NumberAnimation on x {
                    id: marqueeAnim
                    from: 0
                    to: -marqueeClip.unitW
                    duration: marqueeClip.animDuration
                    loops: Animation.Infinite
                    running: tickerRoot.shouldShow && marqueeClip.unitW > 10
                }
            }
        }

        // Soft left & right fade masks inside marquee edges
        Rectangle {
            anchors.left: badgeBox.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.topMargin: 2
            width: 34
            z: 2
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#D80B0F17" }
                GradientStop { position: 1.0; color: "#000B0F17" }
            }
        }
        Rectangle {
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.topMargin: 2
            width: 44
            z: 2
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#000B0F17" }
                GradientStop { position: 1.0; color: "#D80B0F17" }
            }
        }
    }
}
