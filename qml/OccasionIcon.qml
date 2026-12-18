import QtQuick

Item {
    id: iconRoot

    property string iconName: "hibiscus"

    readonly property color accentColor: {
        if (iconName === "clover") return "#4ADE80"
        if (iconName === "lettuce") return "#86EFAC"
        if (iconName === "cactus") return "#34D399"
        if (iconName === "hibiscus") return "#FB7185"
        if (iconName === "tortoise") return "#FBBF24"
        if (iconName === "sun") return "#FCD34D"
        if (iconName === "bath") return "#38BDF8"
        if (iconName === "moon") return "#A5B4FC"
        if (iconName === "strawberry") return "#F87171"
        return "#6EE7B7"
    }

    onIconNameChanged: canvas.requestPaint()
    onWidthChanged: canvas.requestPaint()
    onHeightChanged: canvas.requestPaint()

    Canvas {
        id: canvas
        anchors.fill: parent

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.clearRect(0, 0, width, height)
            var s = Math.min(width, height)
            ctx.save()
            ctx.translate(width * 0.5, height * 0.5)
            ctx.scale(s / 64.0, s / 64.0)

            function drawRoundedRect(x, y, rw, rh, rad) {
                var r = Math.min(rad, rw * 0.5, rh * 0.5)
                ctx.beginPath()
                ctx.moveTo(x + r, y)
                ctx.lineTo(x + rw - r, y)
                ctx.arcTo(x + rw, y, x + rw, y + r, r)
                ctx.lineTo(x + rw, y + rh - r)
                ctx.arcTo(x + rw, y + rh, x + rw - r, y + rh, r)
                ctx.lineTo(x + r, y + rh)
                ctx.arcTo(x, y + rh, x, y + rh - r, r)
                ctx.lineTo(x, y + r)
                ctx.arcTo(x, y, x + r, y, r)
                ctx.closePath()
            }

            function fillEllipse(cx, cy, rx, ry, rot) {
                ctx.save()
                ctx.translate(cx, cy)
                if (rot) ctx.rotate(rot)
                ctx.scale(rx, ry)
                ctx.beginPath()
                ctx.arc(0, 0, 1, 0, Math.PI * 2)
                ctx.fill()
                ctx.restore()
            }

            function strokeEllipse(cx, cy, rx, ry, lw) {
                ctx.save()
                ctx.translate(cx, cy)
                ctx.scale(rx, ry)
                ctx.lineWidth = lw / Math.min(rx, ry)
                ctx.beginPath()
                ctx.arc(0, 0, 1, 0, Math.PI * 2)
                ctx.stroke()
                ctx.restore()
            }

            var kind = iconRoot.iconName

            if (kind === "clover") {
                // 4-leaf clover with gentle curved stem
                ctx.strokeStyle = "#22C55E"
                ctx.lineWidth = 3.6
                ctx.lineCap = "round"
                ctx.beginPath()
                ctx.moveTo(0, 4)
                ctx.quadraticCurveTo(3, 18, 12, 26)
                ctx.stroke()

                var angles = [-Math.PI * 0.75, -Math.PI * 0.25, Math.PI * 0.25, Math.PI * 0.75]
                for (var i = 0; i < 4; i++) {
                    ctx.save()
                    ctx.rotate(angles[i])
                    ctx.fillStyle = (i % 2 === 0) ? "#4ADE80" : "#22C55E"
                    ctx.beginPath()
                    ctx.moveTo(0, 0)
                    ctx.bezierCurveTo(-11, -6, -13, -21, -2, -22)
                    ctx.bezierCurveTo(0, -18, 0, -18, 2, -22)
                    ctx.bezierCurveTo(13, -21, 11, -6, 0, 0)
                    ctx.closePath()
                    ctx.fill()
                    ctx.restore()
                }
                ctx.fillStyle = "#BBF7D0"
                ctx.beginPath()
                ctx.arc(0, 0, 3.2, 0, Math.PI * 2)
                ctx.fill()
            } else if (kind === "lettuce") {
                // Layered crisp romaine / leafy greens
                // Outer leaves
                ctx.fillStyle = "#22C55E"
                ctx.beginPath()
                ctx.moveTo(-4, 22)
                ctx.bezierCurveTo(-24, 14, -27, -8, -14, -19)
                ctx.bezierCurveTo(-8, -25, 2, -20, 4, -10)
                ctx.bezierCurveTo(6, 4, 2, 16, -4, 22)
                ctx.closePath()
                ctx.fill()

                ctx.fillStyle = "#4ADE80"
                ctx.beginPath()
                ctx.moveTo(4, 22)
                ctx.bezierCurveTo(24, 14, 27, -6, 15, -18)
                ctx.bezierCurveTo(9, -24, 0, -18, -2, -8)
                ctx.bezierCurveTo(-4, 6, 0, 16, 4, 22)
                ctx.closePath()
                ctx.fill()

                // Center crisp leaf
                ctx.fillStyle = "#86EFAC"
                ctx.beginPath()
                ctx.moveTo(0, 23)
                ctx.bezierCurveTo(-15, 10, -14, -16, 0, -25)
                ctx.bezierCurveTo(14, -16, 15, 10, 0, 23)
                ctx.closePath()
                ctx.fill()

                // Light center ribs
                ctx.strokeStyle = "#ECFDF5"
                ctx.lineWidth = 2.4
                ctx.lineCap = "round"
                ctx.beginPath()
                ctx.moveTo(0, 21)
                ctx.lineTo(0, -14)
                ctx.moveTo(0, 8)
                ctx.lineTo(-8, -2)
                ctx.moveTo(0, 4)
                ctx.lineTo(8, -6)
                ctx.stroke()
            } else if (kind === "cactus") {
                // Desert cactus / prickly pear with tiny pink flower on top
                ctx.fillStyle = "#34D399"
                ctx.strokeStyle = "#059669"
                ctx.lineWidth = 1.6

                // Main trunk
                drawRoundedRect(-7.5, -18, 15, 42, 7.5)
                ctx.fill()

                // Left arm
                ctx.beginPath()
                ctx.moveTo(-7, 4)
                ctx.lineTo(-17, 4)
                ctx.quadraticCurveTo(-22, 4, -22, -2)
                ctx.lineTo(-22, -11)
                ctx.arc(-17.5, -11, 4.5, Math.PI, 0, false)
                ctx.lineTo(-13, -3)
                ctx.lineTo(-7, -3)
                ctx.closePath()
                ctx.fill()

                // Right arm
                ctx.beginPath()
                ctx.moveTo(7, -1)
                ctx.lineTo(17, -1)
                ctx.quadraticCurveTo(22, -1, 22, -7)
                ctx.lineTo(22, -15)
                ctx.arc(17.5, -15, 4.5, 0, Math.PI, true)
                ctx.lineTo(13, -8)
                ctx.lineTo(7, -8)
                ctx.closePath()
                ctx.fill()

                // Subtle vertical ribs
                ctx.strokeStyle = "#A7F3D0"
                ctx.lineWidth = 1.5
                ctx.beginPath()
                ctx.moveTo(-2.5, -13); ctx.lineTo(-2.5, 19)
                ctx.moveTo(2.5, -13); ctx.lineTo(2.5, 19)
                ctx.stroke()

                // Tiny bloom on crown
                ctx.fillStyle = "#FB7185"
                ctx.beginPath()
                ctx.arc(-3.5, -20, 3.6, 0, Math.PI * 2)
                ctx.arc(3.5, -20, 3.6, 0, Math.PI * 2)
                ctx.arc(0, -23.5, 3.8, 0, Math.PI * 2)
                ctx.fill()
                ctx.fillStyle = "#FDE047"
                ctx.beginPath()
                ctx.arc(0, -20.5, 2.2, 0, Math.PI * 2)
                ctx.fill()
            } else if (kind === "hibiscus") {
                // Vibrant 5-petal hibiscus flower with golden stamen
                for (var p = 0; p < 5; p++) {
                    ctx.save()
                    ctx.rotate(p * (Math.PI * 2 / 5) - Math.PI / 2)
                    ctx.fillStyle = (p % 2 === 0) ? "#FB7185" : "#F43F5E"
                    ctx.beginPath()
                    ctx.moveTo(0, 0)
                    ctx.bezierCurveTo(-13, -7, -16, -24, 0, -25)
                    ctx.bezierCurveTo(16, -24, 13, -7, 0, 0)
                    ctx.closePath()
                    ctx.fill()
                    // Inner blush highlight
                    ctx.fillStyle = "#FDA4AF"
                    fillEllipse(0, -13, 3.8, 6.5, 0)
                    ctx.restore()
                }
                // Deep crimson center
                ctx.fillStyle = "#9F1239"
                ctx.beginPath()
                ctx.arc(0, 0, 5.2, 0, Math.PI * 2)
                ctx.fill()
                // Curved golden stamen
                ctx.strokeStyle = "#FDE047"
                ctx.lineWidth = 2.6
                ctx.lineCap = "round"
                ctx.beginPath()
                ctx.moveTo(0, 0)
                ctx.quadraticCurveTo(8, -6, 14, -14)
                ctx.stroke()
                ctx.fillStyle = "#FEF08A"
                ctx.beginPath()
                ctx.arc(14.5, -14.5, 3.2, 0, Math.PI * 2)
                ctx.arc(11.5, -11.0, 2.0, 0, Math.PI * 2)
                ctx.fill()
            } else if (kind === "tortoise") {
                // Cute sulcata tortoise side profile
                // Legs
                ctx.fillStyle = "#D97706"
                drawRoundedRect(-16, 7, 8, 12, 3.5)
                ctx.fill()
                drawRoundedRect(5, 7, 8, 12, 3.5)
                ctx.fill()
                // Head & neck
                ctx.fillStyle = "#F59E0B"
                ctx.beginPath()
                ctx.moveTo(13, 4)
                ctx.quadraticCurveTo(22, 2, 24, -4)
                ctx.arc(21, -5, 5.5, 0, Math.PI * 2)
                ctx.fill()
                // Eye
                ctx.fillStyle = "#0B0F17"
                ctx.beginPath()
                ctx.arc(23.5, -6.5, 1.5, 0, Math.PI * 2)
                ctx.fill()
                // Domed shell
                ctx.fillStyle = "#FBBF24"
                ctx.beginPath()
                ctx.arc(-2, 9, 19, Math.PI, 0, false)
                ctx.closePath()
                ctx.fill()
                // Scute pattern
                ctx.strokeStyle = "#92400E"
                ctx.lineWidth = 2.0
                ctx.beginPath()
                ctx.arc(-2, 9, 19, Math.PI, 0, false)
                ctx.moveTo(-21, 9); ctx.lineTo(17, 9)
                ctx.moveTo(-11, -7); ctx.lineTo(-13, 9)
                ctx.moveTo(7, -7); ctx.lineTo(9, 9)
                ctx.moveTo(-15, 0); ctx.lineTo(11, 0)
                ctx.stroke()
            } else if (kind === "sun") {
                // Radiant warm sun
                ctx.strokeStyle = "#FCD34D"
                ctx.lineWidth = 3.2
                ctx.lineCap = "round"
                for (var r = 0; r < 8; r++) {
                    var a = r * Math.PI / 4
                    ctx.beginPath()
                    ctx.moveTo(Math.cos(a) * 16, Math.sin(a) * 16)
                    ctx.lineTo(Math.cos(a) * 24, Math.sin(a) * 24)
                    ctx.stroke()
                }
                ctx.fillStyle = "#F59E0B"
                ctx.beginPath()
                ctx.arc(0, 0, 12.5, 0, Math.PI * 2)
                ctx.fill()
                ctx.fillStyle = "#FEF08A"
                ctx.beginPath()
                ctx.arc(-2.5, -2.5, 7.5, 0, Math.PI * 2)
                ctx.fill()
            } else if (kind === "bath") {
                // Water droplets + ripple
                ctx.fillStyle = "#38BDF8"
                ctx.beginPath()
                ctx.moveTo(0, -23)
                ctx.bezierCurveTo(15, -4, 16, 12, 0, 14)
                ctx.bezierCurveTo(-16, 12, -15, -4, 0, -23)
                ctx.closePath()
                ctx.fill()
                // Gloss highlight
                ctx.fillStyle = "#E0F2FE"
                fillEllipse(-4.5, 1, 2.5, 5.5, -0.25)
                // Water ripple below
                ctx.strokeStyle = "#7DD3FC"
                strokeEllipse(0, 18, 19, 4.5, 2.4)
            } else if (kind === "moon") {
                // Crescent moon + twinkling stars
                ctx.fillStyle = "#A5B4FC"
                ctx.beginPath()
                ctx.arc(-2, 0, 18, 0.35, Math.PI * 2 - 0.35, false)
                ctx.arc(7, -4, 14.5, Math.PI * 2 - 0.65, 0.65, true)
                ctx.closePath()
                ctx.fill()
                // Two tiny stars
                ctx.fillStyle = "#E0E7FF"
                function drawStar(cx, cy, rad) {
                    ctx.beginPath()
                    ctx.moveTo(cx, cy - rad)
                    ctx.lineTo(cx + rad * 0.3, cy - rad * 0.3)
                    ctx.lineTo(cx + rad, cy)
                    ctx.lineTo(cx + rad * 0.3, cy + rad * 0.3)
                    ctx.lineTo(cx, cy + rad)
                    ctx.lineTo(cx - rad * 0.3, cy + rad * 0.3)
                    ctx.lineTo(cx - rad, cy)
                    ctx.lineTo(cx - rad * 0.3, cy - rad * 0.3)
                    ctx.closePath()
                    ctx.fill()
                }
                drawStar(16, -14, 5.5)
                drawStar(20, 3, 3.8)
            } else if (kind === "strawberry") {
                // Cute strawberry treat
                ctx.fillStyle = "#F43F5E"
                ctx.beginPath()
                ctx.moveTo(0, 23)
                ctx.bezierCurveTo(-18, 12, -21, -8, -11, -14)
                ctx.bezierCurveTo(-4, -17, 4, -17, 11, -14)
                ctx.bezierCurveTo(21, -8, 18, 12, 0, 23)
                ctx.closePath()
                ctx.fill()
                // Seeds
                ctx.fillStyle = "#FEF08A"
                var seeds = [[-7,-4],[0,-5],[7,-4],[-9,4],[-3,5],[4,5],[9,3],[-4,13],[3,13]]
                for (var j = 0; j < seeds.length; j++) {
                    fillEllipse(seeds[j][0], seeds[j][1], 1.3, 2.0, 0)
                }
                // Leafy green crown
                ctx.fillStyle = "#4ADE80"
                ctx.beginPath()
                ctx.moveTo(0, -10)
                ctx.lineTo(-14, -16)
                ctx.lineTo(-5, -18)
                ctx.lineTo(0, -25)
                ctx.lineTo(5, -18)
                ctx.lineTo(14, -16)
                ctx.closePath()
                ctx.fill()
            }

            ctx.restore()
        }
    }
}
