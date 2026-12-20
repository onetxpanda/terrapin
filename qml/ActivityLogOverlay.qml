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
    readonly property int eligibleCount: {
        var raw = items || []
        var c = 0
        for (var i = 0; i < raw.length; ++i) {
            if (raw[i] && raw[i].display !== false) ++c
        }
        return c
    }
    // Intrinsic height independent of customMidH so OverlayLayout mid-slot sizing
    // can never feed back into naturalHeight and cause a QML binding loop.
    readonly property real naturalHeight: {
        var rows = Math.max(1, Math.min(Math.max(1, Math.min(6, maxItems)), eligibleCount))
        var chromeH = showHeader ? 96 : 36
        return Math.max(showHeader ? 120 : 72, chromeH + rows * 44)
    }

    readonly property var displayItems: {
        var raw = items || []
        var list = []
        for (var i = 0; i < raw.length; ++i) {
            var ev = raw[i]
            if (!ev) continue
            if (ev.display === false) continue
            list.push(ev)
        }
        var cap = Math.max(1, Math.min(6, maxItems))
        if (isMid && customMidH > 0) {
            var chromeH = showHeader ? 96 : 36
            var availRowsH = Math.max(38, Math.round(customMidH) - chromeH)
            var maxFit = Math.max(1, Math.floor((availRowsH + 10) / 46))
            cap = Math.min(cap, maxFit)
        }
        if (list.length <= cap) return list
        return list.slice(list.length - cap)
    }

    FontLoader {
        id: phosphorFont
        source: "qrc:/fonts/Phosphor.ttf"
    }

    function kindColor(kind) {
        if (kind === "day") return "#FDE047"
        if (kind === "yard") return "#BEF264"
        if (kind === "patrol") return "#4ADE80"
        if (kind === "pool") return "#38BDF8"
        if (kind === "house") return "#34D399"
        if (kind === "uv") return "#FDE047"
        if (kind === "nap") return "#C4B5FD"
        if (kind === "night") return "#A5B4FC"
        return "#CBD5E1"
    }

    function kindGlyph(kind) {
        if (kind === "day") return "\uE5B6"     // sun-horizon
        if (kind === "yard") return "\uEBAE"    // plant
        if (kind === "patrol") return "\uEA88"  // footprints
        if (kind === "pool") return "\uE6DE"    // waves
        if (kind === "house") return "\uE2C2"   // house
        if (kind === "nap") return "\uE53E"     // cloud-moon
        if (kind === "night") return "\uE58E"   // moon-stars
        return ""
    }

    function statusKind(st) {
        var s = String(st || "").toLowerCase()
        if (s.indexOf("nap") >= 0) return "nap"
        if (s.indexOf("sleep") >= 0 || s.indexOf("bed") >= 0) return "night"
        if (s.indexOf("swim") >= 0 || s.indexOf("pool") >= 0) return "pool"
        if (s.indexOf("patrol") >= 0) return "patrol"
        if (s.indexOf("yard") >= 0 || s.indexOf("out") >= 0) return "yard"
        if (s.indexOf("inside") >= 0 || s.indexOf("house") >= 0) return "house"
        return "info"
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

                Text {
                    Layout.fillWidth: true
                    text: "TODAY'S ACTIVITY"
                    color: "#94A3B8"
                    font.pixelSize: 24
                    font.weight: Font.Bold
                    font.letterSpacing: 1.2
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

                Item {
                    Layout.preferredWidth: 34
                    Layout.preferredHeight: 34
                    Layout.alignment: Qt.AlignVCenter
                    readonly property string stKind: actRoot.statusKind(actRoot.statusText)
                    readonly property string stGlyph: actRoot.kindGlyph(stKind)

                    Text {
                        anchors.centerIn: parent
                        visible: parent.stGlyph.length > 0
                        text: parent.stGlyph
                        font.family: phosphorFont.name
                        font.pixelSize: 30
                        color: actRoot.kindColor(parent.stKind)
                        style: Text.Outline
                        styleColor: color
                    }

                    Rectangle {
                        anchors.centerIn: parent
                        visible: parent.stGlyph.length === 0
                        width: 11
                        height: 11
                        radius: 5.5
                        color: actRoot.kindColor(parent.stKind)
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: actRoot.statusText.length > 0 ? actRoot.statusText : "Hanging out inside"
                    color: "#E2E8F0"
                    font.pixelSize: 28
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

                    Item {
                        Layout.preferredWidth: 34
                        Layout.preferredHeight: 34
                        Layout.alignment: Qt.AlignVCenter
                        readonly property string evKind: String(modelData.kind || "info")
                        readonly property string evGlyph: actRoot.kindGlyph(evKind)

                        Text {
                            anchors.centerIn: parent
                            visible: parent.evGlyph.length > 0
                            text: parent.evGlyph
                            font.family: phosphorFont.name
                            font.pixelSize: 30
                            color: actRoot.kindColor(parent.evKind)
                            style: Text.Outline
                            styleColor: color
                        }

                        Rectangle {
                            anchors.centerIn: parent
                            visible: parent.evGlyph.length === 0
                            width: 11
                            height: 11
                            radius: 5.5
                            color: actRoot.kindColor(parent.evKind)
                        }
                    }

                    Text {
                        text: String(modelData.time || "")
                        color: "#94A3B8"
                        font.pixelSize: 25
                        font.weight: Font.Medium
                        Layout.preferredWidth: 128
                        Layout.alignment: Qt.AlignVCenter
                    }

                    Text {
                        Layout.fillWidth: true
                        text: String(modelData.text || "")
                        color: index === (actRoot.displayItems.length - 1) ? "#FFFFFF" : "#CBD5E1"
                        font.pixelSize: 28
                        font.weight: index === (actRoot.displayItems.length - 1) ? Font.DemiBold : Font.Normal
                        elide: Text.ElideRight
                        Layout.alignment: Qt.AlignVCenter
                    }
                }
            }
        }
    }
}
