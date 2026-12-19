import QtQuick

Item {
    id: bubbleRoot

    property bool active: false
    property string mode: "thought" // "thought" | "speech"
    property string text: ""
    property real x1Pct: 0.0
    property real y1Pct: 0.0
    property real x2Pct: 0.0
    property real y2Pct: 0.0
    property real cxPct: 50.0
    property real cyPct: 50.0
    property int videoWidth: 0
    property int videoHeight: 0
    property int bottomOffset: 0

    readonly property string cleanText: (text || "").trim()
    readonly property bool shouldShow: active && cleanText.length > 0

    visible: opacity > 0.01
    opacity: shouldShow ? 1.0 : 0.0
    clip: true

    Behavior on opacity {
        NumberAnimation { duration: 320; easing.type: Easing.OutCubic }
    }

    readonly property real videoAspect: (videoWidth > 0 && videoHeight > 0)
        ? (videoWidth / videoHeight)
        : (width > 0 && height > 0 ? (width / height) : (16.0 / 9.0))
    readonly property real itemAspect: (height > 0) ? (width / height) : videoAspect

    readonly property real paintW: (itemAspect > videoAspect) ? (height * videoAspect) : width
    readonly property real paintH: (itemAspect > videoAspect) ? height : (width / videoAspect)
    readonly property real paintX: (width - paintW) * 0.5
    readonly property real paintY: (height - paintH) * 0.5

    function clampPct(v) { return Math.max(0.0, Math.min(100.0, v)) }

    property real px1: paintX + paintW * (clampPct(x1Pct) / 100.0)
    property real py1: paintY + paintH * (clampPct(y1Pct) / 100.0)
    property real px2: paintX + paintW * (clampPct(x2Pct) / 100.0)
    property real py2: paintY + paintH * (clampPct(y2Pct) / 100.0)
    property real pcx: paintX + paintW * (clampPct(cxPct) / 100.0)
    property real pcy: paintY + paintH * (clampPct(cyPct) / 100.0)

    Behavior on px1 { NumberAnimation { duration: 500; easing.type: Easing.OutCubic } }
    Behavior on py1 { NumberAnimation { duration: 500; easing.type: Easing.OutCubic } }
    Behavior on px2 { NumberAnimation { duration: 500; easing.type: Easing.OutCubic } }
    Behavior on py2 { NumberAnimation { duration: 500; easing.type: Easing.OutCubic } }
    Behavior on pcx { NumberAnimation { duration: 500; easing.type: Easing.OutCubic } }
    Behavior on pcy { NumberAnimation { duration: 500; easing.type: Easing.OutCubic } }

    readonly property real boxW: Math.max(0.0, px2 - px1)
    readonly property real boxH: Math.max(0.0, py2 - py1)

    // Hidden metric Text to compute crisp bubble dimensions before painting
    Text {
        id: measureText
        visible: false
        text: bubbleRoot.cleanText
        font.pixelSize: 22
        font.weight: Font.Medium
        font.italic: bubbleRoot.mode === "thought"
        width: Math.min(340, implicitWidth)
        wrapMode: Text.WordWrap
        lineHeight: 1.24
    }

    readonly property real textW: Math.max(120, Math.min(340, measureText.paintedWidth))
    readonly property real textH: Math.max(28, measureText.paintedHeight)
    readonly property real padX: mode === "thought" ? 42 : 28
    readonly property real padY: mode === "thought" ? 32 : 20
    readonly property real bubbleW: Math.round(textW + padX * 2)
    readonly property real bubbleH: Math.round(textH + padY * 2)

    readonly property int edgePad: 32
    readonly property int trailGap: mode === "thought" ? 56 : 26

    // Anchor near upper edge of Pickle's bounding box; flip below if near top edge, flip left if near right edge
    readonly property real targetHeadX: boxW > 12 ? (px1 + boxW * 0.52) : pcx
    readonly property real targetTopY: boxH > 12 ? (py1 + boxH * 0.14) : pcy
    readonly property real targetBotY: boxH > 12 ? (py2 - boxH * 0.08) : pcy

    readonly property bool placeBelow: (targetTopY - bubbleH - trailGap) < (paintY + edgePad + 16)
    readonly property bool flipLeft: (targetHeadX + bubbleW * 0.72) > (paintX + paintW - edgePad)

    readonly property real rawBubbleX: flipLeft
        ? (targetHeadX - bubbleW * 0.78)
        : (targetHeadX - bubbleW * 0.22)
    readonly property real rawBubbleY: placeBelow
        ? (targetBotY + trailGap)
        : (targetTopY - bubbleH - trailGap)

    readonly property real bubbleX: Math.round(Math.max(
        paintX + edgePad,
        Math.min(paintX + paintW - bubbleW - edgePad, rawBubbleX)
    ))
    readonly property real bubbleY: Math.round(Math.max(
        paintY + edgePad,
        Math.min(paintY + paintH - bubbleH - edgePad - bottomOffset, rawBubbleY)
    ))

    // Anchor point on Pickle's side and connection point on the bubble's edge
    readonly property real anchorX: Math.max(paintX + 20, Math.min(paintX + paintW - 20, targetHeadX))
    readonly property real anchorY: placeBelow ? targetBotY : targetTopY
    readonly property real exitX: Math.max(bubbleX + 46, Math.min(bubbleX + bubbleW - 46,
        flipLeft ? (bubbleX + bubbleW * 0.72) : (bubbleX + bubbleW * 0.28)))
    readonly property real exitY: placeBelow ? (bubbleY + 6) : (bubbleY + bubbleH - 6)

    // Calm sequential pearl shimmer (only for thought mode — NO bouncing!)
    property real pearlPhase: 0.0
    SequentialAnimation {
        running: bubbleRoot.shouldShow && bubbleRoot.mode === "thought"
        loops: Animation.Infinite
        NumberAnimation { target: bubbleRoot; property: "pearlPhase"; from: 0.0; to: 1.0; duration: 2800; easing.type: Easing.InOutSine }
        PauseAnimation { duration: 800 }
    }

    function pearlAlpha(idx) {
        // idx 0 = closest to Pickle, 1 = middle, 2 = closest to cloud
        var center = idx === 0 ? 0.22 : (idx === 1 ? 0.50 : 0.78)
        var d = Math.abs(pearlPhase - center)
        var boost = Math.max(0.0, 1.0 - d / 0.28)
        return 0.66 + 0.34 * boost
    }

    // Trailing graduated pearls for Thought mode (smooth gentle curve, no bounce)
    Repeater {
        model: bubbleRoot.mode === "thought" ? 3 : 0
        Item {
            required property int index
            // t = 0.16 (smallest, near Pickle), 0.48 (mid), 0.80 (largest, near cloud)
            readonly property real t: index === 0 ? 0.14 : (index === 1 ? 0.46 : 0.78)
            readonly property real diam: index === 0 ? 11 : (index === 1 ? 16 : 23)
            readonly property real curveSign: bubbleRoot.flipLeft ? 1.0 : -1.0
            readonly property real midOffset: Math.sin(t * Math.PI) * 14.0 * curveSign
            readonly property real cx: bubbleRoot.anchorX + (bubbleRoot.exitX - bubbleRoot.anchorX) * t + midOffset
            readonly property real cy: bubbleRoot.anchorY + (bubbleRoot.exitY - bubbleRoot.anchorY) * t

            x: Math.round(cx - diam * 0.5)
            y: Math.round(cy - diam * 0.5)
            width: diam
            height: diam
            opacity: bubbleRoot.pearlAlpha(index)

            // Soft shadow
            Rectangle {
                anchors.fill: parent
                anchors.topMargin: 3
                anchors.bottomMargin: -3
                radius: width * 0.5
                color: "#38000000"
            }
            // Frosted pearl body
            Rectangle {
                anchors.fill: parent
                radius: width * 0.5
                border.width: 1.5
                border.color: "#78CBD5E1"
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#FAFFFFFF" }
                    GradientStop { position: 1.0; color: "#E6E2E8F0" }
                }
                // Subtle specular highlight
                Rectangle {
                    width: parent.width * 0.42
                    height: parent.height * 0.28
                    radius: height * 0.5
                    x: parent.width * 0.22
                    y: parent.height * 0.16
                    color: "#B8FFFFFF"
                }
            }
        }
    }

    // Main bubble container with subtle entrance scale (steady once visible)
    Item {
        id: bubbleBox
        x: bubbleRoot.bubbleX
        y: bubbleRoot.bubbleY
        width: bubbleRoot.bubbleW
        height: bubbleRoot.bubbleH
        scale: bubbleRoot.shouldShow ? 1.0 : 0.94
        transformOrigin: bubbleRoot.placeBelow ? Item.Top : Item.Bottom

        Behavior on scale {
            NumberAnimation { duration: 320; easing.type: Easing.OutCubic }
        }

        // High-DPI painted silhouette (organic sculpted cloud OR seamless curved-tail speech card)
        Canvas {
            id: bubbleCanvas
            readonly property int pad: 26
            x: -pad
            y: -pad
            width: parent.width + pad * 2
            height: parent.height + pad * 2 + (bubbleRoot.mode === "speech" ? 36 : 0)

            property string drawMode: bubbleRoot.mode
            property bool drawBelow: bubbleRoot.placeBelow
            property bool drawFlip: bubbleRoot.flipLeft
            property real drawW: parent.width
            property real drawH: parent.height

            onDrawModeChanged: requestPaint()
            onDrawBelowChanged: requestPaint()
            onDrawFlipChanged: requestPaint()
            onDrawWChanged: requestPaint()
            onDrawHChanged: requestPaint()
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()

            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                ctx.clearRect(0, 0, width, height)

                var ox = pad
                var oy = pad
                var bw = drawW
                var bh = drawH
                if (bw < 20 || bh < 20) return

                if (drawMode === "thought") {
                    // Build a clean, refined multi-lobe editorial cloud path
                    function traceCloudPath(c, shiftY) {
                        var left = ox + 18
                        var right = ox + bw - 18
                        var top = oy + 14 + shiftY
                        var bot = oy + bh - 14 + shiftY
                        var midX = ox + bw * 0.5
                        var midY = oy + bh * 0.5 + shiftY
                        var wSpan = right - left

                        c.beginPath()
                        // Start left-upper lobe
                        c.moveTo(left + wSpan * 0.08, top + 6)
                        // Top scalloped arcs (3 generous smooth lobes across the top)
                        c.bezierCurveTo(
                            left + wSpan * 0.14, top - 22,
                            left + wSpan * 0.42, top - 22,
                            midX - wSpan * 0.04, top - 4
                        )
                        c.bezierCurveTo(
                            midX + wSpan * 0.08, top - 24,
                            right - wSpan * 0.18, top - 20,
                            right - wSpan * 0.06, top + 6
                        )
                        // Right side plump lobe
                        c.bezierCurveTo(
                            right + 22, top + (bot - top) * 0.14,
                            right + 22, bot - (bot - top) * 0.14,
                            right - wSpan * 0.06, bot - 4
                        )
                        // Bottom scalloped arcs (gentle pillowy base)
                        c.bezierCurveTo(
                            right - wSpan * 0.16, bot + 18,
                            midX + wSpan * 0.08, bot + 18,
                            midX, bot + 3
                        )
                        c.bezierCurveTo(
                            midX - wSpan * 0.12, bot + 19,
                            left + wSpan * 0.16, bot + 17,
                            left + wSpan * 0.06, bot - 4
                        )
                        // Left side plump lobe back to start
                        c.bezierCurveTo(
                            left - 22, bot - (bot - top) * 0.14,
                            left - 22, top + (bot - top) * 0.14,
                            left + wSpan * 0.08, top + 6
                        )
                        c.closePath()
                    }

                    // 1. Soft layered ambient shadow
                    ctx.save()
                    traceCloudPath(ctx, 10)
                    ctx.fillStyle = "rgba(7, 11, 20, 0.24)"
                    ctx.fill()
                    ctx.restore()

                    ctx.save()
                    traceCloudPath(ctx, 5)
                    ctx.fillStyle = "rgba(7, 11, 20, 0.16)"
                    ctx.fill()
                    ctx.restore()

                    // 2. Pearl-alabaster vertical gradient fill
                    ctx.save()
                    traceCloudPath(ctx, 0)
                    var grad = ctx.createLinearGradient(0, oy - 12, 0, oy + bh + 12)
                    grad.addColorStop(0.0, "rgba(255, 255, 255, 0.97)")
                    grad.addColorStop(0.65, "rgba(246, 249, 253, 0.95)")
                    grad.addColorStop(1.0, "rgba(229, 236, 246, 0.94)")
                    ctx.fillStyle = grad
                    ctx.fill()

                    // Crisp hairline slate-pearl contour
                    ctx.lineWidth = 2.0
                    ctx.strokeStyle = "rgba(148, 163, 184, 0.45)"
                    ctx.stroke()
                    ctx.restore()

                    // 3. Delicate inner top sheen
                    ctx.save()
                    ctx.translate(ox + bw * 0.38, oy + 14)
                    ctx.scale(Math.max(1, bw * 0.22), 5)
                    ctx.beginPath()
                    ctx.arc(0, 0, 1, 0, Math.PI * 2)
                    ctx.fillStyle = "rgba(255, 255, 255, 0.72)"
                    ctx.fill()
                    ctx.restore()
                } else {
                    // Speech mode: unified rounded card + sculpted curved pointer tail (zero seam)
                    var r = 22
                    var tailBaseX = drawFlip ? (ox + bw * 0.74) : (ox + bw * 0.26)
                    var tailSpan = 20
                    var tailTipX = drawFlip ? (tailBaseX + 16) : (tailBaseX - 16)
                    var tailLen = 22

                    function traceSpeechPath(c, shiftY) {
                        var x0 = ox
                        var y0 = oy + shiftY
                        var x1 = ox + bw
                        var y1 = oy + bh + shiftY

                        c.beginPath()
                        c.moveTo(x0 + r, y0)
                        if (drawBelow) {
                            // Tail on top edge pointing upward to Pickle
                            var tl = Math.max(x0 + r + 4, tailBaseX - tailSpan * 0.5)
                            var tr = Math.min(x1 - r - 4, tailBaseX + tailSpan * 0.5)
                            c.lineTo(tl, y0)
                            c.quadraticCurveTo(tl + 2, y0 - tailLen * 0.55, tailTipX, y0 - tailLen)
                            c.quadraticCurveTo(tr - 1, y0 - tailLen * 0.35, tr, y0)
                        }
                        c.lineTo(x1 - r, y0)
                        c.arcTo(x1, y0, x1, y0 + r, r)
                        c.lineTo(x1, y1 - r)
                        c.arcTo(x1, y1, x1 - r, y1, r)
                        if (!drawBelow) {
                            // Tail on bottom edge pointing downward to Pickle
                            var br = Math.min(x1 - r - 4, tailBaseX + tailSpan * 0.5)
                            var bl = Math.max(x0 + r + 4, tailBaseX - tailSpan * 0.5)
                            c.lineTo(br, y1)
                            c.quadraticCurveTo(br - 2, y1 + tailLen * 0.55, tailTipX, y1 + tailLen)
                            c.quadraticCurveTo(bl + 1, y1 + tailLen * 0.35, bl, y1)
                        }
                        c.lineTo(x0 + r, y1)
                        c.arcTo(x0, y1, x0, y1 - r, r)
                        c.lineTo(x0, y0 + r)
                        c.arcTo(x0, y0, x0 + r, y0, r)
                        c.closePath()
                    }

                    // Layered soft shadow
                    ctx.save()
                    traceSpeechPath(ctx, 9)
                    ctx.fillStyle = "rgba(7, 11, 20, 0.28)"
                    ctx.fill()
                    ctx.restore()

                    ctx.save()
                    traceSpeechPath(ctx, 4)
                    ctx.fillStyle = "rgba(7, 11, 20, 0.16)"
                    ctx.fill()
                    ctx.restore()

                    // Pearl gradient body
                    ctx.save()
                    traceSpeechPath(ctx, 0)
                    var sgrad = ctx.createLinearGradient(0, oy, 0, oy + bh)
                    sgrad.addColorStop(0.0, "rgba(255, 255, 255, 0.97)")
                    sgrad.addColorStop(1.0, "rgba(236, 242, 250, 0.95)")
                    ctx.fillStyle = sgrad
                    ctx.fill()

                    ctx.lineWidth = 2.0
                    ctx.strokeStyle = "rgba(148, 163, 184, 0.45)"
                    ctx.stroke()
                    ctx.restore()
                }
            }
        }

        // Crisp readable caption text centered inside bubble
        Text {
            anchors.centerIn: parent
            width: bubbleRoot.textW + 4
            text: bubbleRoot.cleanText
            color: "#0F172A"
            font.pixelSize: 22
            font.weight: Font.Medium
            font.italic: bubbleRoot.mode === "thought"
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            lineHeight: 1.24
        }
    }
}
