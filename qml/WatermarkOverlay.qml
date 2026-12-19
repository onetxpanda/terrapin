import QtQuick
import QtQuick.Layouts

Item {
    id: wmRoot

    property bool active: false
    property string corner: "top-right" // top-left | top-right | mid-left | mid-right | bottom-left | bottom-right
    property string title: "PICKLE CAM"
    property string subtitle: "LIVE TORTOISE HABITAT"
    property bool showStatus: true
    property string activityStatus: ""
    property bool tortoiseInYard: false
    property bool uvOn: false
    property int bottomOffset: 0
    property real customMidY: -1
    property real customMidH: -1

    readonly property bool isMid: corner === "mid-left" || corner === "mid-right"
    readonly property real naturalHeight: col.implicitHeight + 8

    readonly property bool alignRight: corner === "top-right" || corner === "mid-right" || corner === "bottom-right"
    readonly property string autoStatusLabel: {
        var st = String(activityStatus || "").toLowerCase()
        if (st.indexOf("sleep") >= 0 || st.indexOf("bed") >= 0) return "SLEEPING"
        if (st.indexOf("nap") >= 0) return "NAPPING"
        if (st.indexOf("yard") >= 0 || st.indexOf("outside") >= 0 || tortoiseInYard) return "OUTSIDE"
        if (uvOn) return "BASKING"
        return "LIVE"
    }
    readonly property color statusDotColor: {
        var st = String(activityStatus || "").toLowerCase()
        if (st.indexOf("sleep") >= 0 || st.indexOf("bed") >= 0) return "#818CF8"
        if (st.indexOf("nap") >= 0) return "#C4B5FD"
        if (st.indexOf("yard") >= 0 || st.indexOf("outside") >= 0 || tortoiseInYard) return "#A3E635"
        if (uvOn) return "#FBBF24"
        return "#34D399"
    }

    readonly property int edgeMargin: 32
    readonly property real parentW: parent ? parent.width : 1920
    readonly property real parentH: parent ? parent.height : 1080

    width: col.implicitWidth + 8
    height: col.implicitHeight + 8

    x: alignRight ? Math.round(parentW - width - edgeMargin) : edgeMargin
    y: {
        if (corner === "top-left" || corner === "top-right") return edgeMargin
        if (isMid) {
            if (customMidY >= 0 && customMidH > 0) {
                return Math.round(customMidY + (customMidH - height) * 0.5)
            }
            return customMidY >= 0 ? Math.round(customMidY) : Math.round((parentH - bottomOffset - height) * 0.5)
        }
        return Math.round(parentH - height - edgeMargin - bottomOffset)
    }

    visible: opacity > 0.01
    opacity: active ? 1.0 : 0.0

    Behavior on opacity { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on x { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on y { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }

    // Pure boxless floating documentary typography with crisp multi-layer soft shadow
    ColumnLayout {
        id: col
        anchors.fill: parent
        spacing: 3

        RowLayout {
            Layout.alignment: wmRoot.alignRight ? Qt.AlignRight : Qt.AlignLeft
            spacing: 10

            // Optional subtle live status dot + tag
            Row {
                visible: wmRoot.showStatus
                spacing: 6
                Layout.alignment: Qt.AlignVCenter

                Rectangle {
                    width: 9
                    height: 9
                    radius: 4.5
                    anchors.verticalCenter: parent.verticalCenter
                    color: wmRoot.statusDotColor
                    border.width: 1
                    border.color: "#44000000"
                }

                Text {
                    text: wmRoot.autoStatusLabel
                    color: "#E2E8F0"
                    font.pixelSize: 15
                    font.weight: Font.Bold
                    font.letterSpacing: 1.6
                    style: Text.Outline
                    styleColor: "#66000000"
                    anchors.verticalCenter: parent.verticalCenter
                }

                Text {
                    text: "\u00B7"
                    color: "#94A3B8"
                    font.pixelSize: 18
                    font.weight: Font.Bold
                    anchors.verticalCenter: parent.verticalCenter
                }
            }

            // Soft offset shadow + crisp white title
            Item {
                implicitWidth: titleFg.implicitWidth
                implicitHeight: titleFg.implicitHeight

                Text {
                    x: 0
                    y: 2
                    text: String(wmRoot.title || "PICKLE CAM").toUpperCase()
                    color: "#99000000"
                    font.pixelSize: 28
                    font.weight: Font.Bold
                    font.letterSpacing: 3.2
                }
                Text {
                    id: titleFg
                    text: String(wmRoot.title || "PICKLE CAM").toUpperCase()
                    color: "#F2FFFFFF"
                    font.pixelSize: 28
                    font.weight: Font.Bold
                    font.letterSpacing: 3.2
                    style: Text.Outline
                    styleColor: "#40000000"
                }
            }
        }

        // Subtitle line
        Item {
            visible: String(wmRoot.subtitle || "").trim().length > 0
            Layout.alignment: wmRoot.alignRight ? Qt.AlignRight : Qt.AlignLeft
            implicitWidth: subFg.implicitWidth
            implicitHeight: subFg.implicitHeight

            Text {
                x: 0
                y: 2
                text: String(wmRoot.subtitle || "").toUpperCase()
                color: "#88000000"
                font.pixelSize: 14
                font.weight: Font.DemiBold
                font.letterSpacing: 2.4
            }
            Text {
                id: subFg
                text: String(wmRoot.subtitle || "").toUpperCase()
                color: "#D8E2E8F0"
                font.pixelSize: 14
                font.weight: Font.DemiBold
                font.letterSpacing: 2.4
                style: Text.Outline
                styleColor: "#38000000"
            }
        }
    }
}
