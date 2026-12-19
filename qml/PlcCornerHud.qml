import QtQuick
import QtQuick.Layouts

Item {
    id: hud

    FontLoader {
        id: phosphorFont
        source: "qrc:/fonts/Phosphor.ttf"
    }

    property bool isYard: false
    property string corner: "top-left" // top-left | top-right | mid-left | mid-right | bottom-left | bottom-right
    property int bottomOffset: 0
    property real customMidY: -1
    property real customMidH: -1
    property bool showHeader: true
    property bool showClock: true
    property bool showYardTitleWeather: false
    property bool showYardForecast: true

    property real houseTemp: 0.0
    property bool hasHouseTemp: false
    property real houseRh: 0.0
    property bool hasHouseRh: false

    property real floorTemp: 0.0
    property bool hasFloorTemp: false

    property real shellTemp: 0.0
    property bool hasShellTemp: false

    property real yardTemp: 0.0
    property bool hasYardTemp: false
    property real yardRh: 0.0
    property bool hasYardRh: false

    property string thermostatAction: "idle" // "heating" | "cooling" | "idle"
    property string preset: ""
    property real targetLow: 80.0
    property real targetHigh: 85.0
    property bool fanOn: false
    property bool uvOn: false
    property string weather: ""
    property string weatherRaw: ""

    property string forecast3hCondition: ""
    property real forecast3hTemp: 0.0
    property bool hasForecast3hTemp: false
    property bool hasForecast3h: false
    property string forecast6hCondition: ""
    property real forecast6hTemp: 0.0
    property bool hasForecast6hTemp: false
    property bool hasForecast6h: false

    property string clockText: ""

    readonly property bool isMid: corner === "mid-left" || corner === "mid-right"
    readonly property int edgeMargin: 32
    readonly property real parentW: parent ? parent.width : 1920
    readonly property real parentH: parent ? parent.height : 1080
    readonly property real naturalHeight: card.implicitHeight

    width: 545
    implicitHeight: card.implicitHeight
    height: (isMid && customMidH > 0) ? Math.round(customMidH) : Math.round(card.implicitHeight)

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

    Behavior on x { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on y { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on height { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }

    function fmtTemp(val, hasVal, suffix) {
        if (!hasVal) return "--.-" + (suffix || "°")
        return Number(val).toFixed(1) + (suffix || "°")
    }

    function fmtRh(val, hasVal) {
        if (!hasVal) return "--% RH"
        return Math.round(val) + "% RH"
    }

    function clampRatio(val) {
        var minScale = 60.0
        var maxScale = 90.0
        var r = (val - minScale) / (maxScale - minScale)
        if (r < 0.0) return 0.0
        if (r > 1.0) return 1.0
        return r
    }

    function weatherGlyph(cond) {
        var c = String(cond || "").toLowerCase()
        if (c === "sunny" || c === "clear") return "\uE472"        // sun
        if (c === "clear-night") return "\uE58E"                   // moon-stars
        if (c === "partlycloudy") return "\uE540"                  // cloud-sun
        if (c === "partlycloudy-night") return "\uE53E"            // cloud-moon
        if (c === "cloudy") return "\uE1AA"                        // cloud
        if (c === "rainy" || c === "pouring") return "\uE1B4"      // cloud-rain
        if (c === "lightning" || c === "lightning-rainy") return "\uE1B2" // cloud-lightning
        if (c === "snowy" || c === "snowy-rainy" || c === "hail") return "\uE1B8" // cloud-snow
        if (c === "fog") return "\uE53C"                           // cloud-fog
        if (c === "windy" || c === "windy-variant") return "\uE5D2" // wind
        return "\uE1AA"                                            // cloud fallback
    }

    function weatherColor(cond) {
        var c = String(cond || "").toLowerCase()
        if (c === "sunny" || c === "clear") return "#FDE047"
        if (c === "clear-night") return "#A5B4FC"
        if (c === "partlycloudy") return "#FCD34D"
        if (c === "partlycloudy-night") return "#A5B4FC"
        if (c === "rainy" || c === "pouring") return "#60A5FA"
        if (c === "lightning" || c === "lightning-rainy") return "#FDE047"
        if (c === "snowy" || c === "snowy-rainy" || c === "hail") return "#E0F2FE"
        if (c === "windy" || c === "windy-variant") return "#7DD3FC"
        return "#CBD5E1"
    }

    function actionLabel(act) {
        if (act === "heating") return "HEAT"
        if (act === "cooling") return "COOL"
        return "IDLE"
    }

    function actionBg(act) {
        if (act === "heating") return "#3DF59E0B"
        if (act === "cooling") return "#3D38BDF8"
        return "#4764748B"
    }

    function actionBorder(act) {
        if (act === "heating") return "#8CF59E0B"
        if (act === "cooling") return "#8C38BDF8"
        return "#5994A3B8"
    }

    function actionFg(act) {
        if (act === "heating") return "#FCD34D"
        if (act === "cooling") return "#7DD3FC"
        return "#CBD5E1"
    }

    function updateClock() {
        var now = new Date()
        clockText = Qt.formatTime(now, "h:mm AP")
    }

    Component.onCompleted: updateClock()

    Timer {
        interval: 1000
        running: hud.visible && hud.showClock
        repeat: true
        onTriggered: hud.updateClock()
    }

    // Soft drop shadow behind card
    Rectangle {
        anchors.fill: card
        anchors.topMargin: 10
        anchors.leftMargin: 0
        anchors.rightMargin: 0
        anchors.bottomMargin: -10
        radius: card.radius + 4
        color: "#48000000"
    }

    // Frosted glass Variant A card
    Rectangle {
        id: card
        width: parent.width
        implicitHeight: cardCol.implicitHeight + 44
        height: Math.max(implicitHeight, hud.height)
        radius: 25
        color: "#C20B0F17"
        border.color: "#22FFFFFF"
        border.width: 2

        ColumnLayout {
            id: cardCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 24
            anchors.leftMargin: 28
            anchors.rightMargin: 28
            spacing: 0

            // ── Top header row ──────────────────────────────────────────────
            ColumnLayout {
                visible: hud.showHeader
                Layout.fillWidth: true
                spacing: 0

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    Text {
                        Layout.fillWidth: true
                        textFormat: Text.RichText
                        text: {
                            if (hud.isYard) {
                                var w = (hud.showYardTitleWeather && hud.weather.length > 0) ? (" · " + hud.weather) : ""
                                return "<b style='color:#FFFFFF;'>YARD PEN</b>" + w
                            } else {
                                var p = hud.preset.length > 0 ? (" · " + hud.preset) : ""
                                return "<b style='color:#FFFFFF;'>INSIDE HOUSE</b>" + p
                            }
                        }
                        color: "#CBD5E1"
                        font.pixelSize: 24
                        elide: Text.ElideRight
                    }

                    Text {
                        visible: hud.showClock && hud.clockText.length > 0
                        text: hud.clockText
                        color: "#CBD5E1"
                        font.pixelSize: 24
                        font.weight: Font.Medium
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.topMargin: 12
                    Layout.bottomMargin: 16
                    height: 2
                    color: "#1AFFFFFF"
                }
            }

            // ── Main row: Big Temp + RH on left, Status Badges on right ─────
            RowLayout {
                Layout.fillWidth: true
                spacing: 16

                ColumnLayout {
                    Layout.alignment: Qt.AlignTop
                    spacing: 4

                    Text {
                        text: hud.isYard
                              ? hud.fmtTemp(hud.yardTemp, hud.hasYardTemp, "°")
                              : hud.fmtTemp(hud.houseTemp, hud.hasHouseTemp, "°")
                        color: "#FFFFFF"
                        font.pixelSize: 70
                        font.weight: Font.ExtraBold
                        font.letterSpacing: -1.5
                        lineHeight: 0.95
                    }

                    Text {
                        text: hud.isYard
                              ? hud.fmtRh(hud.yardRh, hud.hasYardRh)
                              : hud.fmtRh(hud.houseRh, hud.hasHouseRh)
                        color: "#93C5FD"
                        font.pixelSize: 28
                        font.weight: Font.DemiBold
                    }
                }

                Item { Layout.fillWidth: true }

                ColumnLayout {
                    Layout.alignment: Qt.AlignTop | Qt.AlignRight
                    spacing: 12

                    // House mode: HEAT / COOL / IDLE badge
                    Rectangle {
                        visible: !hud.isYard
                        Layout.alignment: Qt.AlignRight
                        radius: 12
                        color: hud.actionBg(hud.thermostatAction)
                        border.color: hud.actionBorder(hud.thermostatAction)
                        border.width: 2
                        implicitWidth: actTxt.implicitWidth + 30
                        implicitHeight: actTxt.implicitHeight + 12

                        Text {
                            id: actTxt
                            anchors.centerIn: parent
                            text: hud.actionLabel(hud.thermostatAction)
                            color: hud.actionFg(hud.thermostatAction)
                            font.pixelSize: 24
                            font.weight: Font.ExtraBold
                            font.letterSpacing: 1.0
                        }
                    }

                    // House mode: Fan icon badge + UV pill
                    RowLayout {
                        visible: !hud.isYard
                        Layout.alignment: Qt.AlignRight
                        spacing: 12

                        // Fan badge
                        Rectangle {
                            radius: 12
                            color: hud.fanOn ? "#3822C55E" : "#4D475569"
                            border.color: hud.fanOn ? "#8C22C55E" : "#4764748B"
                            border.width: 2
                            implicitWidth: 52
                            implicitHeight: 42

                            Canvas {
                                id: fanCanvas
                                width: 30
                                height: 30
                                anchors.centerIn: parent
                                property color bladeColor: hud.fanOn ? "#86EFAC" : "#64748B"
                                onBladeColorChanged: requestPaint()

                                onPaint: {
                                    var ctx = getContext("2d")
                                    ctx.reset()
                                    ctx.clearRect(0, 0, width, height)
                                    ctx.fillStyle = bladeColor
                                    var cx = width / 2
                                    var cy = height / 2
                                    ctx.translate(cx, cy)
                                    for (var i = 0; i < 4; i++) {
                                        ctx.save()
                                        ctx.rotate(i * Math.PI / 2)
                                        ctx.beginPath()
                                        ctx.moveTo(0, -2.2)
                                        ctx.bezierCurveTo(6.5, -12.5, 13.5, -9.5, 11.5, -2.5)
                                        ctx.bezierCurveTo(9.5, 2.0, 3.0, 1.5, 0, -2.2)
                                        ctx.closePath()
                                        ctx.fill()
                                        ctx.restore()
                                    }
                                    ctx.beginPath()
                                    ctx.arc(0, 0, 3.2, 0, Math.PI * 2)
                                    ctx.fill()
                                }

                                RotationAnimator on rotation {
                                    from: 0
                                    to: 360
                                    duration: 1600
                                    loops: Animation.Infinite
                                    running: hud.visible && !hud.isYard && hud.fanOn
                                }
                            }
                        }

                        // UV pill
                        Rectangle {
                            radius: 12
                            color: hud.uvOn ? "#4DA855F7" : "#4D475569"
                            border.color: hud.uvOn ? "#A6C084FC" : "#5264748B"
                            border.width: 2
                            implicitWidth: uvTxt.implicitWidth + 28
                            implicitHeight: 42

                            Text {
                                id: uvTxt
                                anchors.centerIn: parent
                                text: "UV"
                                color: hud.uvOn ? "#F3E8FF" : "#94A3B8"
                                font.pixelSize: 24
                                font.weight: Font.ExtraBold
                                font.letterSpacing: 1.0
                            }
                        }
                    }

                    // Yard mode: Option B — 3 compact tiles (NOW · +3H · +6H)
                    RowLayout {
                        visible: hud.isYard && hud.showYardForecast && (hud.weatherRaw.length > 0 || hud.hasForecast3h || hud.hasForecast6h)
                        Layout.alignment: Qt.AlignVCenter | Qt.AlignRight
                        spacing: 8

                        Repeater {
                            model: [
                                { label: "NOW", isNow: true,  active: hud.weatherRaw.length > 0, cond: hud.weatherRaw,          temp: hud.yardTemp,      hasTemp: hud.hasYardTemp },
                                { label: "+3H", isNow: false, active: hud.hasForecast3h,         cond: hud.forecast3hCondition, temp: hud.forecast3hTemp, hasTemp: hud.hasForecast3hTemp },
                                { label: "+6H", isNow: false, active: hud.hasForecast6h,         cond: hud.forecast6hCondition, temp: hud.forecast6hTemp, hasTemp: hud.hasForecast6hTemp }
                            ]

                            Rectangle {
                                visible: modelData.active
                                implicitWidth: 82
                                implicitHeight: 117
                                radius: 15
                                color: modelData.isNow ? "#1F38BDF8" : "#2264748B"
                                border.color: modelData.isNow ? "#5938BDF8" : "#4494A3B8"
                                border.width: 2

                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.topMargin: 8
                                    anchors.bottomMargin: 8
                                    anchors.leftMargin: 4
                                    anchors.rightMargin: 4
                                    spacing: 2

                                    Text {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: modelData.label
                                        color: modelData.isNow ? "#7DD3FC" : "#94A3B8"
                                        font.pixelSize: 15
                                        font.weight: Font.ExtraBold
                                        font.letterSpacing: 0.8
                                    }

                                    Item {
                                        Layout.alignment: Qt.AlignHCenter
                                        Layout.preferredWidth: 42
                                        Layout.preferredHeight: 42
                                        readonly property string cond: String(modelData.cond || "").toLowerCase()

                                        Text {
                                            anchors.centerIn: parent
                                            text: hud.weatherGlyph(parent.cond)
                                            font.family: phosphorFont.name
                                            font.pixelSize: 38
                                            color: hud.weatherColor(parent.cond)
                                            style: Text.Outline
                                            styleColor: color
                                        }
                                    }

                                    Text {
                                        Layout.alignment: Qt.AlignHCenter
                                        visible: modelData.hasTemp
                                        text: Math.round(modelData.temp) + "°"
                                        color: "#FFFFFF"
                                        font.pixelSize: 23
                                        font.weight: Font.ExtraBold
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ── PLC Target-Band Range Bar (House mode only, fixed 60–90°F) ──
            ColumnLayout {
                visible: !hud.isYard
                Layout.fillWidth: true
                Layout.topMargin: 16
                spacing: 4

                Item {
                    id: rangeTrackWrap
                    Layout.fillWidth: true
                    height: 30

                    Rectangle {
                        id: rangeTrack
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        height: 14
                        radius: 7
                        color: "#24FFFFFF"

                        Rectangle {
                            property real leftFrac: hud.clampRatio(hud.targetLow)
                            property real rightFrac: hud.clampRatio(hud.targetHigh)
                            x: rangeTrack.width * leftFrac
                            width: Math.max(rangeTrack.width * 0.03, rangeTrack.width * (rightFrac - leftFrac))
                            height: parent.height
                            radius: parent.radius
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0.0; color: "#8C38BDF8" }
                                GradientStop { position: 0.5; color: "#9922C55E" }
                                GradientStop { position: 1.0; color: "#8CF59E0B" }
                            }
                        }
                    }

                    // Marker glow
                    Rectangle {
                        visible: hud.hasHouseTemp
                        width: 38
                        height: 38
                        radius: 19
                        color: "#45FFFFFF"
                        anchors.verticalCenter: parent.verticalCenter
                        x: Math.max(0, Math.min(rangeTrackWrap.width - width,
                            rangeTrackWrap.width * hud.clampRatio(hud.houseTemp) - width / 2))
                    }

                    // Live temp marker dot
                    Rectangle {
                        visible: hud.hasHouseTemp
                        width: 28
                        height: 28
                        radius: 14
                        color: "#FFFFFF"
                        border.color: "#0F172A"
                        border.width: 4
                        anchors.verticalCenter: parent.verticalCenter
                        x: Math.max(0, Math.min(rangeTrackWrap.width - width,
                            rangeTrackWrap.width * hud.clampRatio(hud.houseTemp) - width / 2))
                    }
                }

                // Ticks & labels every 5° from 60° to 90°
                Item {
                    id: tickScale
                    Layout.fillWidth: true
                    height: 32

                    Repeater {
                        model: [60, 65, 70, 75, 80, 85, 90]

                        Item {
                            readonly property real frac: (modelData - 60.0) / 30.0
                            readonly property bool isTargetEdge: Math.abs(modelData - hud.targetLow) < 0.6 || Math.abs(modelData - hud.targetHigh) < 0.6
                            x: 0
                            y: 0
                            width: tickScale.width
                            height: tickScale.height

                            Rectangle {
                                width: 2
                                height: 8
                                radius: 1
                                color: isTargetEdge ? "#99FFFFFF" : "#44FFFFFF"
                                x: Math.max(0, Math.min(tickScale.width - width, Math.round(tickScale.width * frac - width / 2)))
                                y: 0
                            }

                            Text {
                                text: modelData + "°"
                                color: isTargetEdge ? "#E2E8F0" : "#94A3B8"
                                font.pixelSize: 18
                                font.weight: isTargetEdge ? Font.DemiBold : Font.Medium
                                y: 11
                                x: frac <= 0.001 ? 0
                                   : (frac >= 0.999 ? (tickScale.width - implicitWidth)
                                                    : Math.round(tickScale.width * frac - implicitWidth / 2))
                            }
                        }
                    }
                }
            }

            // ── Footer row (House mode only) ────────────────────────────────
            Rectangle {
                visible: !hud.isYard
                Layout.fillWidth: true
                Layout.topMargin: 16
                Layout.bottomMargin: 14
                height: 2
                color: "#1AFFFFFF"
            }

            // House footer: Shell (always shown when strictly valid) + Floor + Yard
            // Wrapped in a zero-min-width Item so text width changes (e.g. Shell crossing 100°F)
            // can never inflate cardCol's layout width or shift upper HUD rows horizontally.
            Item {
                visible: !hud.isYard
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                implicitHeight: footerRow.implicitHeight

                RowLayout {
                    id: footerRow
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8

                    Text {
                        visible: hud.hasShellTemp
                        textFormat: Text.RichText
                        text: "Shell: <b style='color:#FFFFFF;'>" + hud.fmtTemp(hud.shellTemp, hud.hasShellTemp, "°F") + "</b>"
                        color: "#CBD5E1"
                        font.pixelSize: 21
                    }

                    Text {
                        Layout.fillWidth: true
                        horizontalAlignment: hud.hasShellTemp ? Text.AlignHCenter : Text.AlignLeft
                        textFormat: Text.RichText
                        text: "Floor: <b style='color:#FFFFFF;'>" + hud.fmtTemp(hud.floorTemp, hud.hasFloorTemp, "°F") + "</b>"
                        color: "#CBD5E1"
                        font.pixelSize: hud.hasShellTemp ? 21 : 24
                    }

                    Text {
                        textFormat: Text.RichText
                        text: "Yard: <b style='color:#FFFFFF;'>" + hud.fmtTemp(hud.yardTemp, hud.hasYardTemp, "°F") + "</b>"
                        color: "#CBD5E1"
                        font.pixelSize: hud.hasShellTemp ? 21 : 24
                    }
                }
            }
        }
    }
}
