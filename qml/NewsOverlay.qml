import QtQuick
import QtQuick.Layouts

Item {
    id: newsRoot

    property bool active: false
    property string newsStyle: "breaking" // "breaking" | "occasion" | "editorial" | "sunset" | "botanical" | "neon" | "retro" | "sports" | "glass" | "alert" | "classic"
    property string iconName: "hibiscus" // "clover" | "lettuce" | "cactus" | "hibiscus" | "tortoise" | "sun" | "bath" | "moon" | "strawberry"
    property string newsSize: "normal" // "small" | "normal" | "large"
    property string kicker: "BREAKING NEWS"
    property string headline: ""
    property string subline: ""
    property string placement: "bottom-full" // top-full | top-left | top-center | top-right | mid-left | mid-right | bottom-left | bottom-center | bottom-right | bottom-full
    property bool hasTopRightPip: false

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
        if (newsStyle === "editorial") return "FIELD NOTES"
        if (newsStyle === "sunset") return "DESERT WATCH"
        if (newsStyle === "botanical") return "HABITAT LOG"
        if (newsStyle === "neon") return "LIVE FEED"
        if (newsStyle === "retro") return "REC // CAM 01"
        if (newsStyle === "sports") return "LIVE PLAY"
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
        if (newsStyle === "editorial") return editorialCard.implicitWidth
        if (newsStyle === "sunset") return sunsetCard.implicitWidth
        if (newsStyle === "botanical") return botanicalCard.implicitWidth
        if (newsStyle === "neon") return neonCard.implicitWidth
        if (newsStyle === "retro") return retroCard.implicitWidth
        if (newsStyle === "sports") return sportsCard.implicitWidth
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
        if (newsStyle === "editorial") return editorialCard.implicitHeight
        if (newsStyle === "sunset") return sunsetCard.implicitHeight
        if (newsStyle === "botanical") return botanicalCard.implicitHeight
        if (newsStyle === "neon") return neonCard.implicitHeight
        if (newsStyle === "retro") return retroCard.implicitHeight
        if (newsStyle === "sports") return sportsCard.implicitHeight
        return breakingCard.implicitHeight
    }

    width: Math.round(targetWidth)
    height: Math.round(targetHeight)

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
            return Math.round((parentH - height) * 0.5)
        }
        return Math.round(parentH - height - edgeMargin)
    }

    Behavior on x { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on y { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on width { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }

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
            implicitHeight: Math.max(glassRow.implicitHeight + newsRoot.sz(newsRoot.isTopCompact ? 26 : 36), newsRoot.sz(newsRoot.isTopCompact ? 76 : 96))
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
                font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 18 : 24)
                font.weight: Font.Black
                font.letterSpacing: 1.4
            }
        }

        // Main light-slate chyron bar
        Item {
            Layout.fillWidth: true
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

    // ── STYLE 6: DOCUMENTARY (Cinema Gold-Rule Editorial) ────────────────────
    Item {
        id: editorialWrap
        visible: newsRoot.newsStyle === "editorial"
        anchors.fill: parent

        Rectangle {
            anchors.fill: editorialCard
            anchors.topMargin: 10
            anchors.bottomMargin: -10
            radius: 16
            color: "#52000000"
        }

        Rectangle {
            id: editorialCard
            width: parent.width
            implicitWidth: editorialCol.implicitWidth + 56
            implicitHeight: editorialCol.implicitHeight + newsRoot.sz(newsRoot.isTopCompact ? 30 : 40)
            height: implicitHeight
            radius: 14
            color: "#D90A0C10"
            border.color: "#33FACC15"
            border.width: 1.5

            Rectangle {
                anchors.left: parent.left
                anchors.leftMargin: 18
                anchors.top: parent.top
                anchors.topMargin: 16
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 16
                width: 5
                radius: 2
                color: "#FACC15"
            }

            ColumnLayout {
                id: editorialCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 38
                anchors.rightMargin: 26
                spacing: 4

                Text {
                    Layout.fillWidth: true
                    text: newsRoot.resolvedKicker
                    color: "#FACC15"
                    font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 14 : 17)
                    font.weight: Font.Black
                    font.letterSpacing: 3.0
                    elide: Text.ElideRight
                }

                Text {
                    Layout.fillWidth: true
                    text: newsRoot.headline
                    color: "#FAFAF9"
                    font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 27 : 38)
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }

                Text {
                    visible: newsRoot.hasSubline
                    Layout.fillWidth: true
                    text: newsRoot.subline
                    color: "#A8A29E"
                    font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 17 : 21)
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
            }
        }
    }

    // ── STYLE 7: DESERT SUNSET (Warm Terracotta & Gold) ──────────────────────
    Item {
        id: sunsetWrap
        visible: newsRoot.newsStyle === "sunset"
        anchors.fill: parent

        Rectangle {
            anchors.fill: sunsetCard
            anchors.topMargin: 10
            anchors.bottomMargin: -10
            radius: 24
            color: "#55000000"
        }

        Rectangle {
            id: sunsetCard
            width: parent.width
            implicitWidth: sunsetCol.implicitWidth + 56
            implicitHeight: sunsetCol.implicitHeight + newsRoot.sz(newsRoot.isTopCompact ? 32 : 42)
            height: implicitHeight
            radius: 22
            border.color: "#7AFBBF24"
            border.width: 2
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#E67C2D12" }
                GradientStop { position: 0.55; color: "#E69A3412" }
                GradientStop { position: 1.0; color: "#E64A1D48" }
            }

            ColumnLayout {
                id: sunsetCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 26
                anchors.rightMargin: 26
                spacing: 5

                RowLayout {
                    spacing: 8
                    Rectangle {
                        width: 10; height: 10; radius: 5
                        color: "#FDE047"
                        Layout.alignment: Qt.AlignVCenter
                    }
                    Text {
                        Layout.fillWidth: true
                        text: newsRoot.resolvedKicker
                        color: "#FDE68A"
                        font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 14 : 18)
                        font.weight: Font.Black
                        font.letterSpacing: 2.0
                        elide: Text.ElideRight
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: newsRoot.headline
                    color: "#FFFBEB"
                    font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 28 : 39)
                    font.weight: Font.ExtraBold
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }

                Text {
                    visible: newsRoot.hasSubline
                    Layout.fillWidth: true
                    text: newsRoot.subline
                    color: "#FED7AA"
                    font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 17 : 21)
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
            }
        }
    }

    // ── STYLE 8: BOTANICAL (Deep Forest & Sage Gold) ─────────────────────────
    Item {
        id: botanicalWrap
        visible: newsRoot.newsStyle === "botanical"
        anchors.fill: parent

        Rectangle {
            anchors.fill: botanicalCard
            anchors.topMargin: 10
            anchors.bottomMargin: -10
            radius: 22
            color: "#52000000"
        }

        Rectangle {
            id: botanicalCard
            width: parent.width
            implicitWidth: botanicalCol.implicitWidth + 58
            implicitHeight: botanicalCol.implicitHeight + newsRoot.sz(newsRoot.isTopCompact ? 34 : 44)
            height: implicitHeight
            radius: 20
            border.color: "#734ADE80"
            border.width: 2
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#E605241B" }
                GradientStop { position: 1.0; color: "#E60B3B2B" }
            }

            Rectangle {
                anchors.fill: parent
                anchors.margins: 6
                radius: 15
                color: "transparent"
                border.color: "#2EFDE68A"
                border.width: 1
            }

            ColumnLayout {
                id: botanicalCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 28
                anchors.rightMargin: 28
                spacing: 4

                RowLayout {
                    spacing: 8
                    Text {
                        text: "✦"
                        color: "#FDE68A"
                        font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 14 : 18)
                    }
                    Text {
                        Layout.fillWidth: true
                        text: newsRoot.resolvedKicker
                        color: "#86EFAC"
                        font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 14 : 17)
                        font.weight: Font.ExtraBold
                        font.letterSpacing: 2.0
                        elide: Text.ElideRight
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: newsRoot.headline
                    color: "#F0FDF4"
                    font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 27 : 38)
                    font.weight: Font.Bold
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }

                Text {
                    visible: newsRoot.hasSubline
                    Layout.fillWidth: true
                    text: newsRoot.subline
                    color: "#BBF7D0"
                    font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 17 : 21)
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
            }
        }
    }

    // ── STYLE 9: CYBER NEON (Electric Cyan & Magenta Glow) ───────────────────
    Item {
        id: neonWrap
        visible: newsRoot.newsStyle === "neon"
        anchors.fill: parent

        Rectangle {
            anchors.fill: neonCard
            anchors.margins: -3
            radius: 23
            color: "#2E22D3EE"
        }

        Rectangle {
            id: neonCard
            width: parent.width
            implicitWidth: neonCol.implicitWidth + 56
            implicitHeight: neonCol.implicitHeight + newsRoot.sz(newsRoot.isTopCompact ? 38 : 48)
            height: implicitHeight
            radius: 20
            color: "#EB09081B"
            border.color: "#9922D3EE"
            border.width: 2
            clip: true

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 6
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: "#22D3EE" }
                    GradientStop { position: 0.5; color: "#A855F7" }
                    GradientStop { position: 1.0; color: "#EC4899" }
                }
            }

            ColumnLayout {
                id: neonCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: 3
                anchors.leftMargin: 26
                anchors.rightMargin: 26
                spacing: 5

                Text {
                    Layout.fillWidth: true
                    text: newsRoot.resolvedKicker
                    color: "#22D3EE"
                    font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 14 : 18)
                    font.weight: Font.Black
                    font.letterSpacing: 2.2
                    elide: Text.ElideRight
                }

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
                    color: "#D8B4FE"
                    font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 17 : 21)
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
            }
        }
    }

    // ── STYLE 10: RETRO VHS / ARCADE (Scanline CRT) ──────────────────────────
    Item {
        id: retroWrap
        visible: newsRoot.newsStyle === "retro"
        anchors.fill: parent

        Rectangle {
            anchors.fill: retroCard
            anchors.topMargin: 8
            anchors.bottomMargin: -8
            radius: 10
            color: "#5A000000"
        }

        Rectangle {
            id: retroCard
            width: parent.width
            implicitWidth: retroCol.implicitWidth + 52
            implicitHeight: retroCol.implicitHeight + newsRoot.sz(newsRoot.isTopCompact ? 38 : 48)
            height: implicitHeight
            radius: 8
            color: "#ED111318"
            border.color: "#B3F59E0B"
            border.width: 2
            clip: true

            // Top twin retro stripes
            Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 4; color: "#F59E0B" }
            Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.topMargin: 4; height: 3; color: "#14B8A6" }

            // Subtle CRT scanlines
            Column {
                anchors.fill: parent
                spacing: 4
                opacity: 0.08
                Repeater {
                    model: 40
                    Rectangle { width: retroCard.width; height: 2; color: "#FFFFFF" }
                }
            }

            ColumnLayout {
                id: retroCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: 3
                anchors.leftMargin: 24
                anchors.rightMargin: 24
                spacing: 4

                RowLayout {
                    spacing: 8
                    Rectangle {
                        width: 9; height: 9; radius: 4.5
                        color: "#EF4444"
                        Layout.alignment: Qt.AlignVCenter
                    }
                    Text {
                        Layout.fillWidth: true
                        text: newsRoot.resolvedKicker
                        color: "#FBBF24"
                        font.family: "monospace"
                        font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 15 : 19)
                        font.weight: Font.Bold
                        font.letterSpacing: 1.6
                        elide: Text.ElideRight
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: newsRoot.headline
                    color: "#F8FAFC"
                    font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 27 : 38)
                    font.weight: Font.Black
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }

                Text {
                    visible: newsRoot.hasSubline
                    Layout.fillWidth: true
                    text: newsRoot.subline
                    color: "#5EEAD4"
                    font.family: "monospace"
                    font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 16 : 20)
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
            }
        }
    }

    // ── STYLE 11: SPORTS TICKER (Cobalt Block + Electric Lime) ───────────────
    Item {
        id: sportsWrap
        visible: newsRoot.newsStyle === "sports"
        anchors.fill: parent

        Rectangle {
            anchors.fill: sportsCard
            anchors.topMargin: 10
            anchors.bottomMargin: -10
            radius: 14
            color: "#5A000000"
        }

        Rectangle {
            id: sportsCard
            width: parent.width
            implicitWidth: sportsCol.implicitWidth + 52
            implicitHeight: sportsCol.implicitHeight
            height: implicitHeight
            radius: 12
            color: "#E80F172A"
            border.color: "#4D3B82F6"
            border.width: 2
            clip: true

            ColumnLayout {
                id: sportsCol
                width: parent.width
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: sportsHeadRow.implicitHeight + (newsRoot.isTopCompact ? 12 : 16)
                    Layout.preferredHeight: implicitHeight
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: "#2563EB" }
                        GradientStop { position: 0.8; color: "#1D4ED8" }
                        GradientStop { position: 1.0; color: "#1E3A8A" }
                    }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: 7
                        color: "#A3E635"
                    }

                    RowLayout {
                        id: sportsHeadRow
                        anchors.fill: parent
                        anchors.leftMargin: 22
                        anchors.rightMargin: 20
                        Text {
                            Layout.fillWidth: true
                            text: newsRoot.resolvedKicker
                            color: "#FFFFFF"
                            font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 15 : 19)
                            font.weight: Font.Black
                            font.letterSpacing: 1.8
                            elide: Text.ElideRight
                        }
                    }
                }

                Item {
                    Layout.fillWidth: true
                    implicitHeight: sportsBodyCol.implicitHeight + newsRoot.sz(newsRoot.isTopCompact ? 22 : 30)
                    Layout.preferredHeight: implicitHeight

                    ColumnLayout {
                        id: sportsBodyCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 22
                        anchors.rightMargin: 22
                        spacing: 4

                        Text {
                            Layout.fillWidth: true
                            text: newsRoot.headline
                            color: "#FFFFFF"
                            font.pixelSize: newsRoot.sz(newsRoot.isTopCompact ? 28 : 39)
                            font.weight: Font.Black
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }

                        Text {
                            visible: newsRoot.hasSubline
                            Layout.fillWidth: true
                            text: newsRoot.subline
                            color: "#BEF264"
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
