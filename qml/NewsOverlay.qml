import QtQuick
import QtQuick.Layouts

Item {
    id: newsRoot

    property bool active: false
    property string newsStyle: "breaking" // "breaking" | "glass" | "alert" | "classic" | "occasion"
    property string iconName: "hibiscus" // "clover" | "lettuce" | "cactus" | "hibiscus" | "tortoise" | "sun" | "bath" | "moon" | "strawberry"
    property string kicker: "BREAKING NEWS"
    property string headline: ""
    property string subline: ""
    property string placement: "bottom-full" // "bottom-full" | "bottom-left" | "bottom-center" | "bottom-right" | "top-center"
    property bool hasTopRightPip: false

    property string clockText: ""

    readonly property bool isTopCompact: placement === "top-center"
    readonly property string resolvedKicker: {
        var k = (kicker || "").trim()
        if (k.length > 0) return k.toUpperCase()
        if (newsStyle === "glass") return "LIVE UPDATE"
        if (newsStyle === "alert") return "SPECIAL REPORT"
        return "BREAKING NEWS"
    }
    readonly property bool hasSubline: (subline || "").trim().length > 0

    visible: opacity > 0.01
    opacity: active ? 1.0 : 0.0

    Behavior on opacity {
        NumberAnimation { duration: 240; easing.type: Easing.OutCubic }
    }

    function updateClock() {
        clockText = Qt.formatTime(new Date(), "h:mm AP")
    }

    Component.onCompleted: updateClock()
    onActiveChanged: if (active) updateClock()

    Timer {
        interval: 1000
        running: newsRoot.active
        repeat: true
        onTriggered: newsRoot.updateClock()
    }

    readonly property int edgeMargin: 32
    readonly property real parentW: parent ? parent.width : 1920
    readonly property real parentH: parent ? parent.height : 1080

    readonly property real naturalWidth: {
        if (newsStyle === "glass") return glassCard.implicitWidth
        if (newsStyle === "alert") return alertCard.implicitWidth
        if (newsStyle === "classic") return classicWrap.implicitWidth
        if (newsStyle === "occasion") return occasionCard.implicitWidth
        return breakingCard.implicitWidth
    }

    readonly property real targetWidth: {
        if (placement === "bottom-full") {
            return Math.max(400, parentW - edgeMargin * 2)
        }
        if (placement === "top-center") {
            var rightPad = hasTopRightPip ? 521 : edgeMargin
            return Math.max(420, parentW - 605 - rightPad)
        }
        if (placement === "bottom-center") {
            return Math.min(1280, Math.max(760, naturalWidth))
        }
        // bottom-left / bottom-right
        return Math.min(1020, Math.max(680, naturalWidth))
    }

    readonly property real targetHeight: {
        if (newsStyle === "glass") return glassCard.implicitHeight
        if (newsStyle === "alert") return alertCard.implicitHeight
        if (newsStyle === "classic") return classicWrap.implicitHeight
        if (newsStyle === "occasion") return occasionCard.implicitHeight
        return breakingCard.implicitHeight
    }

    width: Math.round(targetWidth)
    height: Math.round(targetHeight)

    x: {
        if (placement === "bottom-full" || placement === "bottom-left") return edgeMargin
        if (placement === "bottom-right") return Math.round(parentW - width - edgeMargin)
        if (placement === "top-center") return 605
        return Math.round((parentW - width) * 0.5)
    }
    y: placement === "top-center"
        ? edgeMargin
        : Math.round(parentH - height - edgeMargin)

    Behavior on x { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
    Behavior on y { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
    Behavior on width { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }

    // ── STYLE 1: BREAKING NEWS (Crimson Broadcast Glass) ─────────────────────
    Item {
        id: breakingWrap
        visible: newsRoot.newsStyle === "breaking"
        anchors.fill: parent

        Rectangle {
            anchors.fill: breakingCard
            anchors.topMargin: 10
            anchors.bottomMargin: -10
            radius: breakingCard.radius + 4
            color: "#55000000"
        }

        Rectangle {
            id: breakingCard
            width: parent.width
            implicitWidth: Math.max(breakingHeadRow.implicitWidth + 48, breakingBodyCol.implicitWidth + 58)
            implicitHeight: breakingCol.implicitHeight
            height: implicitHeight
            radius: 22
            color: "#D60B0F17"

            ColumnLayout {
                id: breakingCol
                width: parent.width
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: breakingHeadRow.implicitHeight + (newsRoot.isTopCompact ? 14 : 18)
                    Layout.preferredHeight: implicitHeight
                    radius: 22
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: "#DC2626" }
                        GradientStop { position: 0.65; color: "#B91C1C" }
                        GradientStop { position: 1.0; color: "#00B91C1C" }
                    }

                    // Square off bottom corners of header band
                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 20
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0.0; color: "#DC2626" }
                            GradientStop { position: 0.65; color: "#B91C1C" }
                            GradientStop { position: 1.0; color: "#00B91C1C" }
                        }
                    }

                    RowLayout {
                        id: breakingHeadRow
                        anchors.fill: parent
                        anchors.leftMargin: 24
                        anchors.rightMargin: 24
                        spacing: 11

                        Rectangle {
                            id: liveDot
                            width: newsRoot.isTopCompact ? 10 : 12
                            height: width
                            radius: width * 0.5
                            color: "#FFFFFF"
                            Layout.alignment: Qt.AlignVCenter

                            SequentialAnimation on opacity {
                                running: newsRoot.active && newsRoot.newsStyle === "breaking"
                                loops: Animation.Infinite
                                NumberAnimation { from: 1.0; to: 0.35; duration: 700; easing.type: Easing.InOutSine }
                                NumberAnimation { from: 0.35; to: 1.0; duration: 700; easing.type: Easing.InOutSine }
                            }
                        }

                        Text {
                            text: newsRoot.resolvedKicker
                            color: "#FFFFFF"
                            font.pixelSize: newsRoot.isTopCompact ? 16 : 21
                            font.weight: Font.Black
                            font.letterSpacing: 1.8
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }

                        Text {
                            text: newsRoot.clockText
                            color: "#DBFFFFFF"
                            font.pixelSize: newsRoot.isTopCompact ? 16 : 20
                            font.weight: Font.Bold
                        }
                    }
                }

                Item {
                    Layout.fillWidth: true
                    implicitHeight: breakingBodyCol.implicitHeight + (newsRoot.isTopCompact ? 22 : 34)
                    Layout.preferredHeight: implicitHeight

                    Rectangle {
                        anchors.left: parent.left
                        anchors.leftMargin: 16
                        anchors.top: parent.top
                        anchors.topMargin: 14
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 14
                        width: 5
                        radius: 2.5
                        color: "#EF4444"
                    }

                    ColumnLayout {
                        id: breakingBodyCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 34
                        anchors.rightMargin: 24
                        spacing: 5

                        Text {
                            Layout.fillWidth: true
                            text: newsRoot.headline
                            color: "#FFFFFF"
                            font.pixelSize: newsRoot.isTopCompact ? 28 : 40
                            font.weight: Font.ExtraBold
                            font.letterSpacing: -0.4
                            elide: Text.ElideRight
                        }

                        Text {
                            visible: newsRoot.hasSubline
                            Layout.fillWidth: true
                            text: newsRoot.subline
                            color: "#CBD5E1"
                            font.pixelSize: newsRoot.isTopCompact ? 18 : 22
                            font.weight: Font.Medium
                            elide: Text.ElideRight
                        }
                    }
                }
            }

            Rectangle {
                anchors.fill: parent
                radius: 22
                color: "transparent"
                border.color: "#24FFFFFF"
                border.width: 2
                z: 5
            }
        }
    }

    // ── STYLE 2: LIVE UPDATE (Variant-A Frosted Glass) ───────────────────────
    Item {
        id: glassWrap
        visible: newsRoot.newsStyle === "glass"
        anchors.fill: parent

        Rectangle {
            anchors.fill: glassCard
            anchors.topMargin: 10
            anchors.bottomMargin: -10
            radius: glassCard.radius + 4
            color: "#4D000000"
        }

        Rectangle {
            id: glassCard
            width: parent.width
            implicitWidth: glassRow.implicitWidth + 52
            implicitHeight: Math.max(glassRow.implicitHeight + (newsRoot.isTopCompact ? 26 : 36), newsRoot.isTopCompact ? 76 : 96)
            height: implicitHeight
            radius: 22
            color: "#C70B0F17"
            border.color: "#22FFFFFF"
            border.width: 2

            RowLayout {
                id: glassRow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 26
                anchors.rightMargin: 26
                spacing: 20

                Rectangle {
                    radius: 12
                    color: "#294CD4A4"
                    border.color: "#734CD4A4"
                    border.width: 2
                    implicitWidth: glassKickerTxt.implicitWidth + (newsRoot.isTopCompact ? 22 : 32)
                    implicitHeight: glassKickerTxt.implicitHeight + (newsRoot.isTopCompact ? 12 : 16)
                    Layout.alignment: Qt.AlignVCenter

                    Text {
                        id: glassKickerTxt
                        anchors.centerIn: parent
                        text: newsRoot.resolvedKicker
                        color: "#6EE7B7"
                        font.pixelSize: newsRoot.isTopCompact ? 15 : 19
                        font.weight: Font.ExtraBold
                        font.letterSpacing: 1.1
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Text {
                        Layout.fillWidth: true
                        text: newsRoot.headline
                        color: "#FFFFFF"
                        font.pixelSize: newsRoot.isTopCompact ? 27 : 36
                        font.weight: Font.Bold
                        elide: Text.ElideRight
                    }

                    Text {
                        visible: newsRoot.hasSubline
                        Layout.fillWidth: true
                        text: newsRoot.subline
                        color: "#CBD5E1"
                        font.pixelSize: newsRoot.isTopCompact ? 17 : 21
                        elide: Text.ElideRight
                    }
                }

                Text {
                    text: newsRoot.clockText
                    color: "#94A3B8"
                    font.pixelSize: newsRoot.isTopCompact ? 17 : 21
                    font.weight: Font.DemiBold
                    Layout.alignment: Qt.AlignVCenter
                }
            }
        }
    }

    // ── STYLE 3: SPECIAL ALERT (Warm Amber Broadcast Glass) ──────────────────
    Item {
        id: alertWrap
        visible: newsRoot.newsStyle === "alert"
        anchors.fill: parent

        Rectangle {
            anchors.fill: alertCard
            anchors.topMargin: 10
            anchors.bottomMargin: -10
            radius: alertCard.radius + 4
            color: "#52000000"
        }

        Rectangle {
            id: alertCard
            width: parent.width
            implicitWidth: Math.max(alertHeadRow.implicitWidth + 48, alertBodyCol.implicitWidth + 48)
            implicitHeight: alertCol.implicitHeight
            height: implicitHeight
            radius: 22
            color: "#D60B0F17"

            ColumnLayout {
                id: alertCol
                width: parent.width
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: alertHeadRow.implicitHeight + (newsRoot.isTopCompact ? 14 : 18)
                    Layout.preferredHeight: implicitHeight
                    radius: 22
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: "#57F59E0B" }
                        GradientStop { position: 1.0; color: "#14F59E0B" }
                    }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 20
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0.0; color: "#57F59E0B" }
                            GradientStop { position: 1.0; color: "#14F59E0B" }
                        }
                    }

                    RowLayout {
                        id: alertHeadRow
                        anchors.fill: parent
                        anchors.leftMargin: 24
                        anchors.rightMargin: 24
                        spacing: 10

                        Text {
                            text: "▲"
                            color: "#FCD34D"
                            font.pixelSize: newsRoot.isTopCompact ? 15 : 19
                            font.weight: Font.Bold
                        }

                        Text {
                            text: newsRoot.resolvedKicker
                            color: "#FCD34D"
                            font.pixelSize: newsRoot.isTopCompact ? 16 : 20
                            font.weight: Font.ExtraBold
                            font.letterSpacing: 1.4
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }

                        Text {
                            text: newsRoot.clockText
                            color: "#CBD5E1"
                            font.pixelSize: newsRoot.isTopCompact ? 16 : 20
                            font.weight: Font.DemiBold
                        }
                    }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 1
                        color: "#47F59E0B"
                    }
                }

                Item {
                    Layout.fillWidth: true
                    implicitHeight: alertBodyCol.implicitHeight + (newsRoot.isTopCompact ? 22 : 34)
                    Layout.preferredHeight: implicitHeight

                    ColumnLayout {
                        id: alertBodyCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 24
                        anchors.rightMargin: 24
                        spacing: 5

                        Text {
                            Layout.fillWidth: true
                            text: newsRoot.headline
                            color: "#FFFFFF"
                            font.pixelSize: newsRoot.isTopCompact ? 27 : 38
                            font.weight: Font.ExtraBold
                            elide: Text.ElideRight
                        }

                        Text {
                            visible: newsRoot.hasSubline
                            Layout.fillWidth: true
                            text: newsRoot.subline
                            color: "#CBD5E1"
                            font.pixelSize: newsRoot.isTopCompact ? 18 : 22
                            elide: Text.ElideRight
                        }
                    }
                }
            }

            Rectangle {
                anchors.fill: parent
                radius: 22
                color: "transparent"
                border.color: "#6BF59E0B"
                border.width: 2
                z: 5
            }
        }
    }

    // ── STYLE 4: CLASSIC TV CHYRON (Crisp Vector Homage) ─────────────────────
    ColumnLayout {
        id: classicWrap
        visible: newsRoot.newsStyle === "classic"
        width: parent.width
        spacing: 0

        // Red kicker tab flush above the left edge
        Rectangle {
            implicitWidth: classicKickerTxt.implicitWidth + 44
            implicitHeight: classicKickerTxt.implicitHeight + (newsRoot.isTopCompact ? 12 : 16)
            radius: 10
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#EF4444" }
                GradientStop { position: 1.0; color: "#B91C1C" }
            }

            // Square off bottom corners so tab joins cleanly with bar
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 10
                color: "#B91C1C"
            }

            Text {
                id: classicKickerTxt
                anchors.centerIn: parent
                text: newsRoot.resolvedKicker
                color: "#FFFFFF"
                font.pixelSize: newsRoot.isTopCompact ? 18 : 24
                font.weight: Font.Black
                font.letterSpacing: 1.4
            }
        }

        // Main light-slate chyron bar with dark clock box on left
        Item {
            Layout.fillWidth: true
            implicitWidth: classicRow.implicitWidth
            implicitHeight: Math.max(classicTextCol.implicitHeight + (newsRoot.isTopCompact ? 22 : 28), newsRoot.isTopCompact ? 62 : 78)
            Layout.preferredHeight: implicitHeight

            Rectangle {
                anchors.fill: classicBar
                anchors.topMargin: 8
                anchors.bottomMargin: -8
                radius: 14
                color: "#55000000"
            }

            Rectangle {
                id: classicBar
                anchors.fill: parent
                radius: 14
                color: "#F2F1F5F9"

                RowLayout {
                    id: classicRow
                    anchors.fill: parent
                    spacing: 0

                    Rectangle {
                        Layout.fillHeight: true
                        implicitWidth: classicClockTxt.implicitWidth + (newsRoot.isTopCompact ? 34 : 50)
                        radius: 14
                        color: "#0B0F17"

                        // Square top-left and right corners of clock block; keep bottom-left rounded
                        Rectangle { anchors.left: parent.left; anchors.top: parent.top; width: 14; height: 14; color: "#0B0F17" }
                        Rectangle { anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 14; color: "#0B0F17" }

                        Text {
                            id: classicClockTxt
                            anchors.centerIn: parent
                            text: newsRoot.clockText
                            color: "#FFFFFF"
                            font.pixelSize: newsRoot.isTopCompact ? 22 : 30
                            font.weight: Font.ExtraBold
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        implicitWidth: classicTextCol.implicitWidth + 52

                        ColumnLayout {
                            id: classicTextCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.leftMargin: 26
                            anchors.rightMargin: 24
                            spacing: 3

                            Text {
                                Layout.fillWidth: true
                                text: newsRoot.headline
                                color: "#0F172A"
                                font.pixelSize: newsRoot.isTopCompact ? 28 : 40
                                font.weight: Font.Black
                                elide: Text.ElideRight
                            }

                            Text {
                                visible: newsRoot.hasSubline
                                Layout.fillWidth: true
                                text: newsRoot.subline
                                color: "#475569"
                                font.pixelSize: newsRoot.isTopCompact ? 17 : 21
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }
    }

    // ── STYLE 5: ICON + MESSAGE CARD (Nature / Tortoise Occasions) ───────────
    Item {
        id: occasionWrap
        visible: newsRoot.newsStyle === "occasion"
        anchors.fill: parent

        Rectangle {
            anchors.fill: occasionCard
            anchors.topMargin: 10
            anchors.bottomMargin: -10
            radius: occasionCard.radius + 4
            color: "#4D000000"
        }

        Rectangle {
            id: occasionCard
            width: parent.width
            implicitWidth: occasionRow.implicitWidth + 52
            implicitHeight: Math.max(occasionRow.implicitHeight + (newsRoot.isTopCompact ? 24 : 34), newsRoot.isTopCompact ? 80 : 108)
            height: implicitHeight
            radius: 22
            color: "#C70B0F17"
            border.color: "#22FFFFFF"
            border.width: 2

            RowLayout {
                id: occasionRow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 22
                anchors.rightMargin: 26
                spacing: 20

                Rectangle {
                    readonly property int boxSize: newsRoot.isTopCompact ? 56 : 74
                    implicitWidth: boxSize
                    implicitHeight: boxSize
                    radius: newsRoot.isTopCompact ? 14 : 18
                    color: Qt.rgba(occIcon.accentColor.r, occIcon.accentColor.g, occIcon.accentColor.b, 0.16)
                    border.color: Qt.rgba(occIcon.accentColor.r, occIcon.accentColor.g, occIcon.accentColor.b, 0.44)
                    border.width: 2
                    Layout.alignment: Qt.AlignVCenter

                    OccasionIcon {
                        id: occIcon
                        anchors.centerIn: parent
                        width: newsRoot.isTopCompact ? 42 : 56
                        height: width
                        iconName: newsRoot.iconName
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3

                    Text {
                        visible: (newsRoot.kicker || "").trim().length > 0
                        Layout.fillWidth: true
                        text: (newsRoot.kicker || "").trim().toUpperCase()
                        color: occIcon.accentColor
                        font.pixelSize: newsRoot.isTopCompact ? 14 : 17
                        font.weight: Font.ExtraBold
                        font.letterSpacing: 1.5
                        elide: Text.ElideRight
                    }

                    Text {
                        Layout.fillWidth: true
                        text: newsRoot.headline
                        color: "#FFFFFF"
                        font.pixelSize: newsRoot.isTopCompact ? 26 : 36
                        font.weight: Font.Bold
                        elide: Text.ElideRight
                    }

                    Text {
                        visible: newsRoot.hasSubline
                        Layout.fillWidth: true
                        text: newsRoot.subline
                        color: "#CBD5E1"
                        font.pixelSize: newsRoot.isTopCompact ? 17 : 21
                        elide: Text.ElideRight
                    }
                }

                Text {
                    text: newsRoot.clockText
                    color: "#94A3B8"
                    font.pixelSize: newsRoot.isTopCompact ? 17 : 21
                    font.weight: Font.DemiBold
                    Layout.alignment: Qt.AlignVCenter
                }
            }
        }
    }
}
