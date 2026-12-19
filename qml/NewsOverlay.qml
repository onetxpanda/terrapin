import QtQuick
import QtQuick.Layouts

Item {
    id: newsRoot

    property bool active: false
    property string newsStyle: "breaking" // "breaking" | "glass" | "alert" | "classic" | "occasion"
    property string iconName: "hibiscus" // "clover" | "lettuce" | "cactus" | "hibiscus" | "tortoise" | "sun" | "bath" | "moon" | "strawberry"
    property string newsSize: "normal" // "small" | "normal" | "large"
    property string kicker: "BREAKING NEWS"
    property string headline: ""
    property string subline: ""
    property string placement: "bottom-full" // top-full | top-left | top-center | top-right | mid-left | mid-right | bottom-left | bottom-center | bottom-right | bottom-full
    property bool hasTopRightPip: false
    property int bottomOffset: 0
    property real customMidY: -1
    property real customMidH: -1

    readonly property bool isMid: placement === "mid-left" || placement === "mid-right"
    readonly property real naturalHeight: targetHeight

    readonly property real sizeFactor: newsSize === "small" ? 0.80 : (newsSize === "large" ? 1.22 : 1.0)
    // Standardized card widths (1920x1080 logical canvas); Medium matches PlcCornerHud (545px).
    readonly property int standardCardWidth: newsSize === "small" ? 420 : (newsSize === "large" ? 760 : 545)
    function sz(px) { return Math.max(10, Math.round(px * sizeFactor)) }

    readonly property bool isTopCompact: placement !== "top-full" && placement !== "bottom-full"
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
        var maxFull = Math.max(400, parentW - edgeMargin * 2)
        if (placement === "bottom-full" || placement === "top-full") {
            return maxFull
        }
        if (placement === "top-center") {
            var rightPad = hasTopRightPip ? 605 : edgeMargin
            var availTop = Math.max(360, parentW - 605 - rightPad)
            return Math.min(standardCardWidth, availTop)
        }
        return Math.min(maxFull, standardCardWidth)
    }

    readonly property real targetHeight: {
        if (newsStyle === "glass") return glassCard.implicitHeight
        if (newsStyle === "alert") return alertCard.implicitHeight
        if (newsStyle === "classic") return classicWrap.implicitHeight
        if (newsStyle === "occasion") return occasionCard.implicitHeight
        return breakingCard.implicitHeight
    }

    width: Math.round(targetWidth)
    height: (isMid && customMidH > 0) ? Math.round(customMidH) : Math.round(targetHeight)

    x: {
        if (placement === "bottom-full" || placement === "top-full" ||
            placement === "top-left" || placement === "mid-left" || placement === "bottom-left") {
            return edgeMargin
        }
        if (placement === "top-right" || placement === "mid-right" || placement === "bottom-right") {
            return Math.round(parentW - width - edgeMargin)
        }
        if (placement === "top-center") {
            var rightPad = hasTopRightPip ? 605 : edgeMargin
            var availTop = Math.max(width, parentW - 605 - rightPad)
            return Math.round(605 + (availTop - width) * 0.5)
        }
        return Math.round((parentW - width) * 0.5)
    }
    y: {
        if (placement === "top-full" || placement === "top-left" ||
            placement === "top-center" || placement === "top-right") {
            return edgeMargin
        }
        if (placement === "mid-left" || placement === "mid-right") {
            return customMidY >= 0 ? Math.round(customMidY) : Math.round((parentH - bottomOffset - height) * 0.5)
        }
        return Math.round(parentH - height - edgeMargin - bottomOffset)
    }

    Behavior on x { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on y { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on width { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on height { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }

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
            height: (newsRoot.isMid && newsRoot.customMidH > 0) ? parent.height : implicitHeight
            radius: 25
            color: "#D60B0F17"
            clip: true

            ColumnLayout {
                id: breakingCol
                anchors.fill: parent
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
                            font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 16 : 21)
                            font.weight: Font.Black
                            font.letterSpacing: 1.8
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    implicitHeight: breakingBodyCol.implicitHeight + newsRoot.sz(newsRoot.isTopCompact ? 22 : 34)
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
                            font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 28 : 40)
                            font.weight: Font.ExtraBold
                            font.letterSpacing: -0.4
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }

                        Text {
                            visible: newsRoot.hasSubline
                            Layout.fillWidth: true
                            text: newsRoot.subline
                            color: "#CBD5E1"
                            font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 18 : 22)
                            font.weight: Font.Medium
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }
                    }
                }
            }

            Rectangle {
                anchors.fill: parent
                radius: 25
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
            implicitHeight: Math.max(glassRow.implicitHeight + newsRoot.sz(newsRoot.isTopCompact ? 26 : 36), newsRoot.sz(newsRoot.isTopCompact ? 76 : 96))
            height: (newsRoot.isMid && newsRoot.customMidH > 0) ? parent.height : implicitHeight
            radius: 25
            color: "#C70B0F17"
            border.color: "#22FFFFFF"
            border.width: 2
            clip: true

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
                    implicitWidth: glassKickerTxt.implicitWidth + newsRoot.sz(newsRoot.isTopCompact ? 22 : 32)
                    implicitHeight: glassKickerTxt.implicitHeight + newsRoot.sz(newsRoot.isTopCompact ? 12 : 16)
                    Layout.alignment: Qt.AlignVCenter

                    Text {
                        id: glassKickerTxt
                        anchors.centerIn: parent
                        text: newsRoot.resolvedKicker
                        color: "#6EE7B7"
                        font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 15 : 19)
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
                        font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 27 : 36)
                        font.weight: Font.Bold
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    Text {
                        visible: newsRoot.hasSubline
                        Layout.fillWidth: true
                        text: newsRoot.subline
                        color: "#CBD5E1"
                        font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 17 : 21)
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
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
            height: (newsRoot.isMid && newsRoot.customMidH > 0) ? parent.height : implicitHeight
            radius: 25
            color: "#D60B0F17"
            clip: true

            ColumnLayout {
                id: alertCol
                anchors.fill: parent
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
                            font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 15 : 19)
                            font.weight: Font.Bold
                        }

                        Text {
                            text: newsRoot.resolvedKicker
                            color: "#FCD34D"
                            font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 16 : 20)
                            font.weight: Font.ExtraBold
                            font.letterSpacing: 1.4
                            elide: Text.ElideRight
                            Layout.fillWidth: true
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
                    Layout.fillHeight: true
                    implicitHeight: alertBodyCol.implicitHeight + newsRoot.sz(newsRoot.isTopCompact ? 22 : 34)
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
                            font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 27 : 38)
                            font.weight: Font.ExtraBold
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }

                        Text {
                            visible: newsRoot.hasSubline
                            Layout.fillWidth: true
                            text: newsRoot.subline
                            color: "#CBD5E1"
                            font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 18 : 22)
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }
                    }
                }
            }

            Rectangle {
                anchors.fill: parent
                radius: 25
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
        height: (newsRoot.isMid && newsRoot.customMidH > 0) ? parent.height : implicitHeight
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
                font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 18 : 24)
                font.weight: Font.Black
                font.letterSpacing: 1.4
            }
        }

        // Main light-slate chyron bar
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            implicitWidth: classicRow.implicitWidth
            implicitHeight: Math.max(classicTextCol.implicitHeight + newsRoot.sz(newsRoot.isTopCompact ? 22 : 28), newsRoot.sz(newsRoot.isTopCompact ? 62 : 78))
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

                // Square top-left corner where kicker tab meets bar
                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    width: 14
                    height: 14
                    color: "#F2F1F5F9"
                }

                RowLayout {
                    id: classicRow
                    anchors.fill: parent
                    spacing: 0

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
                                font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 28 : 40)
                                font.weight: Font.Black
                                wrapMode: Text.WordWrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                            }

                            Text {
                                visible: newsRoot.hasSubline
                                Layout.fillWidth: true
                                text: newsRoot.subline
                                color: "#475569"
                                font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 17 : 21)
                                font.weight: Font.DemiBold
                                wrapMode: Text.WordWrap
                                maximumLineCount: 2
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
            implicitHeight: Math.max(occasionRow.implicitHeight + newsRoot.sz(newsRoot.isTopCompact ? 24 : 34), newsRoot.sz(newsRoot.isTopCompact ? 80 : 108))
            height: (newsRoot.isMid && newsRoot.customMidH > 0) ? parent.height : implicitHeight
            radius: 25
            color: "#C70B0F17"
            border.color: "#22FFFFFF"
            border.width: 2
            clip: true

            RowLayout {
                id: occasionRow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 22
                anchors.rightMargin: 26
                spacing: 20

                Rectangle {
                    readonly property int boxSize: newsRoot.sz(newsRoot.isTopCompact ? 56 : 74)
                    implicitWidth: boxSize
                    implicitHeight: boxSize
                    radius: newsRoot.sz(newsRoot.isTopCompact ? 14 : 18)
                    color: Qt.rgba(occIcon.accentColor.r, occIcon.accentColor.g, occIcon.accentColor.b, 0.16)
                    border.color: Qt.rgba(occIcon.accentColor.r, occIcon.accentColor.g, occIcon.accentColor.b, 0.44)
                    border.width: 2
                    Layout.alignment: Qt.AlignVCenter

                    OccasionIcon {
                        id: occIcon
                        anchors.centerIn: parent
                        width: newsRoot.sz(newsRoot.isTopCompact ? 42 : 56)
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
                        font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 14 : 17)
                        font.weight: Font.ExtraBold
                        font.letterSpacing: 1.5
                        elide: Text.ElideRight
                    }

                    Text {
                        Layout.fillWidth: true
                        text: newsRoot.headline
                        color: "#FFFFFF"
                        font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 26 : 36)
                        font.weight: Font.Bold
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    Text {
                        visible: newsRoot.hasSubline
                        Layout.fillWidth: true
                        text: newsRoot.subline
                        color: "#CBD5E1"
                        font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 17 : 21)
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
