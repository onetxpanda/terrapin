import QtQuick
import QtQuick.Layouts

Item {
    id: actRoot

    property bool active: false
    property string corner: "bottom-left" // top-left | top-right | mid-left | mid-right | bottom-left | bottom-right
    property int maxItems: 4
    property bool showHeader: true
    property var items: []
    property string statusText: ""
    property int bottomOffset: 0
    property real customMidY: -1
    property real customMidH: -1

    readonly property bool isMid: corner === "mid-left" || corner === "mid-right"
    readonly property real naturalHeight: Math.max(showHeader ? 120 : 72, col.implicitHeight + 36)

    readonly property var displayItems: {
        var list = items || []
        var cap = Math.max(1, Math.min(6, maxItems))
        if (isMid && customMidH > 0) {
            var chromeH = showHeader ? 82 : 36
            var availRowsH = Math.max(24, Math.round(customMidH) - chromeH)
            var maxFit = Math.max(1, Math.floor((availRowsH + 10) / 30))
            cap = Math.min(cap, maxFit)
        }
        if (list.length <= cap) return list
        return list.slice(list.length - cap)
    }

    function dotColor(kind) {
        if (kind === "house") return "#34D399"
        if (kind === "yard") return "#A3E635"
        if (kind === "uv") return "#FBBF24"
        if (kind === "nap") return "#C084FC"
        if (kind === "night") return "#818CF8"
        if (kind === "day") return "#38BDF8"
        return "#94A3B8"
    }

    function statusDotColor(st) {
        var s = String(st || "").toLowerCase()
        if (s.indexOf("nap") >= 0) return "#C084FC"
        if (s.indexOf("sleep") >= 0 || s.indexOf("bed") >= 0) return "#818CF8"
        if (s.indexOf("yard") >= 0 || s.indexOf("out") >= 0) return "#A3E635"
        if (s.indexOf("inside") >= 0 || s.indexOf("house") >= 0) return "#34D399"
        return "#94A3B8"
    }

    readonly property int edgeMargin: 32
    readonly property real parentW: parent ? parent.width : 1920
    readonly property real parentH: parent ? parent.height : 1080

    width: 545
    height: (isMid && customMidH > 0) ? Math.round(customMidH) : Math.round(naturalHeight)

    x: (corner === "top-left" || corner === "mid-left" || corner === "bottom-left")
        ? edgeMargin
        : Math.round(parentW - width - edgeMargin)
    y: {
        if (corner === "top-left" || corner === "top-right") return edgeMargin
        if (isMid) {
            return customMidY >= 0 ? Math.round(customMidY) : Math.round((parentH - bottomOffset - height) * 0.5)
        }
        return Math.round(parentH - height - edgeMargin - bottomOffset)
    }

    visible: opacity > 0.01
    opacity: active ? 1.0 : 0.0

    Behavior on opacity { NumberAnimation { duration: 280; easing.type: Easing.OutCubic } }
    Behavior on x { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on y { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on height { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }

    // Soft drop shadow
    Rectangle {
        anchors.fill: card
        anchors.topMargin: 10
        anchors.bottomMargin: -10
        radius: card.radius + 4
        color: "#48000000"
    }

    Rectangle {
        id: card
        width: parent.width
        height: actRoot.height
        radius: 25
        color: "#C20B0F17"
        border.color: "#22FFFFFF"
        border.width: 2
        clip: true

        ColumnLayout {
            id: col
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 22
            anchors.rightMargin: 22
            anchors.topMargin: 18
            spacing: 10

            ColumnLayout {
                visible: actRoot.showHeader
                Layout.fillWidth: true
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: "TODAY'S ACTIVITY"
                        color: "#94A3B8"
                        font.pixelSize: 15
                        font.weight: Font.Bold
                        font.letterSpacing: 1.2
                    }

                    Rectangle {
                        width: 8
                        height: 8
                        radius: 4
                        color: "#34D399"
                        opacity: 0.85
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 1
                    color: "#1AFFFFFF"
                }
            }

            RowLayout {
                visible: actRoot.displayItems.length === 0
                Layout.fillWidth: true
                spacing: 12

                Rectangle {
                    width: 9
                    height: 9
                    radius: 4.5
                    color: actRoot.statusDotColor(actRoot.statusText)
                    Layout.alignment: Qt.AlignVCenter
                }

                Text {
                    Layout.fillWidth: true
                    text: actRoot.statusText.length > 0 ? actRoot.statusText : "Hanging out inside"
                    color: "#E2E8F0"
                    font.pixelSize: 18
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                    Layout.alignment: Qt.AlignVCenter
                }
            }

            Repeater {
                model: actRoot.displayItems
                RowLayout {
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    spacing: 12

                    Rectangle {
                        width: 9
                        height: 9
                        radius: 4.5
                        color: actRoot.dotColor(modelData.kind || "info")
                        Layout.alignment: Qt.AlignVCenter
                    }

                    Text {
                        text: String(modelData.time || "")
                        color: "#94A3B8"
                        font.pixelSize: 16
                        font.weight: Font.Medium
                        Layout.preferredWidth: 86
                        Layout.alignment: Qt.AlignVCenter
                    }

                    Text {
                        Layout.fillWidth: true
                        text: String(modelData.text || "")
                        color: index === (actRoot.displayItems.length - 1) ? "#FFFFFF" : "#CBD5E1"
                        font.pixelSize: 18
                        font.weight: index === (actRoot.displayItems.length - 1) ? Font.DemiBold : Font.Normal
                        elide: Text.ElideRight
                        Layout.alignment: Qt.AlignVCenter
                    }
                }
            }
        }
    }
}
