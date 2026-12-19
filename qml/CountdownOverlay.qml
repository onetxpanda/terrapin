import QtQuick
import QtQuick.Layouts

Item {
    id: cdRoot

    property bool active: false
    property string position: "top-center" // top-center | top-right | mid-left | mid-right | bottom-left | bottom-center | bottom-right
    property string iconName: "lettuce"
    property string label: "Next Feeding"
    property string targetTime: "16:30"    // 24h "HH:MM"
    property int bottomOffset: 0
    property real customMidY: -1
    property real customMidH: -1

    readonly property bool isMid: position === "mid-left" || position === "mid-right"
    readonly property real naturalWidth: pill.implicitWidth
    readonly property real naturalHeight: Math.max(60, row.implicitHeight + 20)

    property string countdownText: "--:--:--"

    function pad2(n) { return n < 10 ? ("0" + n) : String(n) }

    function updateCountdown() {
        var parts = String(targetTime || "16:30").split(":")
        var hh = parseInt(parts[0], 10)
        var mm = parseInt(parts[1], 10)
        if (isNaN(hh) || hh < 0 || hh > 23) hh = 16
        if (isNaN(mm) || mm < 0 || mm > 59) mm = 30

        var now = new Date()
        var target = new Date(now.getFullYear(), now.getMonth(), now.getDate(), hh, mm, 0, 0)
        if (target.getTime() <= now.getTime()) {
            target = new Date(target.getTime() + 86400000)
        }
        var diffSec = Math.max(0, Math.floor((target.getTime() - now.getTime()) / 1000))
        var h = Math.floor(diffSec / 3600)
        var m = Math.floor((diffSec % 3600) / 60)
        var s = diffSec % 60
        countdownText = pad2(h) + ":" + pad2(m) + ":" + pad2(s)
    }

    Component.onCompleted: updateCountdown()
    onTargetTimeChanged: updateCountdown()
    onActiveChanged: if (active) updateCountdown()

    Timer {
        interval: 1000
        repeat: true
        running: cdRoot.active
        onTriggered: cdRoot.updateCountdown()
    }

    readonly property int edgeMargin: 32
    readonly property real parentW: parent ? parent.width : 1920
    readonly property real parentH: parent ? parent.height : 1080

    width: isMid ? 545 : pill.implicitWidth
    height: (isMid && customMidH > 0) ? Math.round(customMidH) : pill.implicitHeight

    x: {
        if (position === "top-left" || position === "mid-left" || position === "bottom-left") return edgeMargin
        if (position === "top-right" || position === "mid-right" || position === "bottom-right") return Math.round(parentW - width - edgeMargin)
        return Math.round((parentW - width) * 0.5)
    }
    y: {
        if (position === "top-left" || position === "top-center" || position === "top-right") return edgeMargin
        if (position === "mid-left" || position === "mid-right") {
            return customMidY >= 0 ? Math.round(customMidY) : Math.round((parentH - bottomOffset - height) * 0.5)
        }
        return Math.round(parentH - height - edgeMargin - bottomOffset)
    }

    visible: opacity > 0.01
    opacity: active ? 1.0 : 0.0

    Behavior on opacity { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
    Behavior on x { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on y { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on height { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }

    // Soft drop shadow
    Rectangle {
        anchors.fill: pill
        anchors.topMargin: 8
        anchors.bottomMargin: -8
        radius: pill.radius + 3
        color: "#48000000"
    }

    Rectangle {
        id: pill
        implicitWidth: row.implicitWidth + 36
        implicitHeight: Math.max(60, row.implicitHeight + 20)
        width: cdRoot.width
        height: cdRoot.height
        radius: cdRoot.isMid ? 25 : Math.round(height * 0.5)
        color: "#C80B0F17"
        border.color: "#26FFFFFF"
        border.width: 2

        RowLayout {
            id: row
            anchors.centerIn: parent
            spacing: 14

            Rectangle {
                width: 38
                height: 38
                radius: 19
                color: "#22FFFFFF"
                border.color: "#33FFFFFF"
                border.width: 1

                OccasionIcon {
                    anchors.centerIn: parent
                    width: 26
                    height: 26
                    iconName: cdRoot.iconName
                }
            }

            ColumnLayout {
                spacing: 1
                Text {
                    text: String(cdRoot.label || "NEXT EVENT").toUpperCase()
                    color: "#94A3B8"
                    font.pixelSize: 13
                    font.weight: Font.Bold
                    font.letterSpacing: 1.1
                }
                Text {
                    text: cdRoot.countdownText
                    color: "#FFFFFF"
                    font.pixelSize: 23
                    font.weight: Font.Bold
                    font.letterSpacing: 0.8
                }
            }
        }
    }
}
