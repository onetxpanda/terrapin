import QtQuick
import QtQuick.Layouts

Item {
    id: hud

    property bool isYard: false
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

    width: 545
    implicitHeight: card.implicitHeight
    height: card.implicitHeight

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
        height: implicitHeight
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

                                    Canvas {
                                        id: wxCanvas
                                        Layout.alignment: Qt.AlignHCenter
                                        Layout.preferredWidth: 42
                                        Layout.preferredHeight: 42
                                        property string cond: String(modelData.cond || "").toLowerCase()
                                        onCondChanged: requestPaint()
                                        Component.onCompleted: requestPaint()

                                        onPaint: {
                                            var ctx = getContext("2d")
                                            ctx.reset()
                                            ctx.clearRect(0, 0, width, height)
                                            ctx.scale(width / 36.0, height / 36.0)
                                            var c = cond
                                            var drawCloud = function(ox, oy, s, fill) {
                                                ctx.fillStyle = fill
                                                ctx.beginPath()
                                                ctx.arc(ox + 11 * s, oy + 19 * s, 6.5 * s, Math.PI * 0.5, Math.PI * 1.5)
                                                ctx.arc(ox + 17 * s, oy + 14 * s, 7.5 * s, Math.PI, Math.PI * 1.95)
                                                ctx.arc(ox + 24.5 * s, oy + 18.5 * s, 6 * s, Math.PI * 1.45, Math.PI * 0.5)
                                                ctx.closePath()
                                                ctx.fill()
                                            }
                                            var drawSun = function(cx, cy, r, rayLen) {
                                                ctx.fillStyle = "#FBBF24"
                                                ctx.strokeStyle = "#FBBF24"
                                                ctx.lineWidth = 2.2
                                                ctx.lineCap = "round"
                                                ctx.beginPath()
                                                ctx.arc(cx, cy, r, 0, Math.PI * 2)
                                                ctx.fill()
                                                for (var i = 0; i < 8; i++) {
                                                    var a = i * Math.PI / 4
                                                    ctx.beginPath()
                                                    ctx.moveTo(cx + Math.cos(a) * (r + 2.8), cy + Math.sin(a) * (r + 2.8))
                                                    ctx.lineTo(cx + Math.cos(a) * (r + 2.8 + rayLen), cy + Math.sin(a) * (r + 2.8 + rayLen))
                                                    ctx.stroke()
                                                }
                                            }

                                            if (c === "sunny" || c === "clear") {
                                                drawSun(18, 18, 7.2, 4.2)
                                            } else if (c === "clear-night") {
                                                ctx.fillStyle = "#93C5FD"
                                                ctx.beginPath()
                                                ctx.arc(17, 18, 10, 0.35 * Math.PI, 1.85 * Math.PI)
                                                ctx.arc(21.5, 14.5, 8.2, 1.75 * Math.PI, 0.55 * Math.PI, true)
                                                ctx.closePath()
                                                ctx.fill()
                                                ctx.fillStyle = "#E0F2FE"
                                                ctx.beginPath(); ctx.arc(26.5, 11, 1.7, 0, Math.PI * 2); ctx.fill()
                                                ctx.beginPath(); ctx.arc(29, 17, 1.2, 0, Math.PI * 2); ctx.fill()
                                            } else if (c === "partlycloudy") {
                                                drawSun(23, 12.5, 5.2, 3.0)
                                                drawCloud(-1, 3, 1.0, "#E2E8F0")
                                            } else if (c === "cloudy") {
                                                drawCloud(3, -1, 0.88, "#94A3B8")
                                                drawCloud(-1, 4, 1.02, "#CBD5E1")
                                            } else if (c === "rainy" || c === "pouring") {
                                                drawCloud(0, -2, 0.98, "#CBD5E1")
                                                ctx.strokeStyle = "#60A5FA"
                                                ctx.lineWidth = 2.3
                                                ctx.lineCap = "round"
                                                var xs = c === "pouring" ? [10, 15.5, 21, 26.5] : [12, 18, 24]
                                                for (var r = 0; r < xs.length; r++) {
                                                    ctx.beginPath()
                                                    ctx.moveTo(xs[r], 24.5)
                                                    ctx.lineTo(xs[r] - 2.4, 31.5)
                                                    ctx.stroke()
                                                }
                                            } else if (c === "lightning" || c === "lightning-rainy") {
                                                drawCloud(0, -3, 0.98, "#CBD5E1")
                                                ctx.fillStyle = "#FCD34D"
                                                ctx.beginPath()
                                                ctx.moveTo(19, 21)
                                                ctx.lineTo(13.5, 28)
                                                ctx.lineTo(17.5, 28)
                                                ctx.lineTo(15.5, 34.5)
                                                ctx.lineTo(23.5, 25.8)
                                                ctx.lineTo(19.2, 25.8)
                                                ctx.closePath()
                                                ctx.fill()
                                                if (c === "lightning-rainy") {
                                                    ctx.strokeStyle = "#60A5FA"
                                                    ctx.lineWidth = 2.0
                                                    ctx.lineCap = "round"
                                                    ctx.beginPath(); ctx.moveTo(10.5, 25); ctx.lineTo(8.5, 31); ctx.stroke()
                                                    ctx.beginPath(); ctx.moveTo(26.5, 25); ctx.lineTo(24.5, 31); ctx.stroke()
                                                }
                                            } else if (c === "snowy" || c === "snowy-rainy" || c === "hail") {
                                                drawCloud(0, -2, 0.98, "#CBD5E1")
                                                ctx.fillStyle = "#E0F2FE"
                                                var pts = [[12, 26], [18, 29], [24, 26], [14.5, 32], [21.5, 32]]
                                                for (var s = 0; s < pts.length; s++) {
                                                    ctx.beginPath()
                                                    ctx.arc(pts[s][0], pts[s][1], 1.8, 0, Math.PI * 2)
                                                    ctx.fill()
                                                }
                                            } else if (c === "fog") {
                                                ctx.strokeStyle = "#94A3B8"
                                                ctx.lineWidth = 2.8
                                                ctx.lineCap = "round"
                                                ctx.beginPath(); ctx.moveTo(6, 12); ctx.lineTo(30, 12); ctx.stroke()
                                                ctx.beginPath(); ctx.moveTo(9, 18.5); ctx.lineTo(28, 18.5); ctx.stroke()
                                                ctx.beginPath(); ctx.moveTo(6, 25); ctx.lineTo(25, 25); ctx.stroke()
                                            } else if (c === "windy" || c === "windy-variant") {
                                                ctx.strokeStyle = "#7DD3FC"
                                                ctx.lineWidth = 2.4
                                                ctx.lineCap = "round"
                                                ctx.beginPath(); ctx.moveTo(5, 13); ctx.lineTo(23, 13); ctx.arc(23, 10, 3, Math.PI * 0.5, -Math.PI * 0.8, true); ctx.stroke()
                                                ctx.beginPath(); ctx.moveTo(5, 19); ctx.lineTo(28, 19); ctx.arc(28, 22, 3, -Math.PI * 0.5, Math.PI * 0.8, false); ctx.stroke()
                                                ctx.beginPath(); ctx.moveTo(9, 25); ctx.lineTo(21, 25); ctx.stroke()
                                            } else {
                                                drawCloud(0, 2, 1.0, "#CBD5E1")
                                            }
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
