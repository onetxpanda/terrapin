/*
 * This is the top level user interface for the application.
 
 * Note that if you need to change this file you should be aware of the reason
 * the elements are arranged this way. Everything visible on the screen MUST
 * be inside the Item with id "rootObject", which allows for the entire interface
 * to be rotated in real-time for devices which have portrait orientation screens.
 * This does not affect the video stream, only the locally attached screen.
 
 * To include elements in the encoded video stream/recording, add them as child
 * elements of the RenderStream. Anything outside that element will only appear
 * on the local screen. This is intended to allow for local display of settings
 * and other overlays that you would not want to be "burned-in" to the video stream
 * or any recordings made from it. 
 *
 * The RenderStream element takes care of all the details to make that work properly,
 * however you may encounter problems if you attempt to resize that element or the
 * outer "rootObject" while the application is running as it was designed for embedded
 * linux platforms without a window manager.
 *
 */
import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

//import GSTCameraItem 1.0
import CameraItem 1.0
import CameraManager 1.0
import ReTerminal 1.0
import RenderStream 1.0
import Go2RtcClient 1.0
import MaskManager 1.0
import SensorTypes 1.0
import Sensors 1.0
import OpenWeather 1.0

ApplicationWindow {
    id: window
    visible: true
    width: headlessMode ? 1280 : Screen.width
    height: headlessMode ? 720 : Screen.height

    property bool breakingNewsEnabled: false
    property string breakingNewsStyle: "breaking"
    property string breakingNewsIcon: "hibiscus"
    property string breakingNewsSize: "normal"
    property string breakingNewsKicker: "BREAKING NEWS"
    property string breakingNewsHeadline: ""
    property string breakingNewsSubline: ""
    property string breakingNewsDefaultPosition: "bottom-full"
    property var breakingNewsCameraPositions: ({})
    property double breakingNewsExpiresAtMs: 0
    property var channelOverlays: ({})

    function applyChannelOverlays(cfg) {
        if (!cfg) return
        channelOverlays = cfg
        resolveAvoidanceZones(true)
    }

    function interleaveBioSlides(staticSlides, statsSlides) {
        var st = staticSlides || []
        var lv = statsSlides || []
        if (lv.length === 0) return st
        if (st.length === 0) return lv
        var out = []
        var pairs = Math.max(st.length, lv.length)
        for (var i = 0; i < pairs; ++i) {
            out.push(st[i % st.length])
            out.push(lv[i % lv.length])
        }
        return out
    }

    readonly property string activeBreakingNewsPosition: {
        var key = window.activeCameraKey || ""
        var map = window.breakingNewsCameraPositions
        if (key.length > 0 && map && map[key]) {
            var entry = map[key]
            if (typeof entry === "object" && entry.mode) return String(entry.mode)
            return String(entry)
        }
        return window.breakingNewsDefaultPosition || "bottom-full"
    }

    function applyBreakingNews(cfg) {
        if (!cfg) return
        breakingNewsStyle = (cfg.style && String(cfg.style).length > 0) ? String(cfg.style) : "breaking"
        breakingNewsIcon = (cfg.icon && String(cfg.icon).length > 0) ? String(cfg.icon) : "hibiscus"
        breakingNewsSize = (cfg.size && String(cfg.size).length > 0) ? String(cfg.size) : "normal"
        breakingNewsKicker = (cfg.kicker !== undefined && cfg.kicker !== null) ? String(cfg.kicker).trim() : ""
        breakingNewsHeadline = (cfg.headline || "").trim()
        breakingNewsSubline = (cfg.subline || "").trim()
        breakingNewsDefaultPosition = (cfg.defaultPosition && String(cfg.defaultPosition).length > 0) ? String(cfg.defaultPosition) : "bottom-full"
        breakingNewsCameraPositions = cfg.cameraPositions || ({})
        breakingNewsExpiresAtMs = Number(cfg.expiresAtMs || 0)
        breakingNewsEnabled = !!cfg.enabled && breakingNewsHeadline.length > 0
        resolveAvoidanceZones(true)
    }

    // ── Dynamic Tortoise Avoidance (uses sensor.tortoise_house_box even when hidden) ──
    readonly property bool activeCameraMatchesHouseBox: {
        var list = window.activeCameras
        var idx = cameraSwitcher.currentIndex
        if (idx < 0 || idx >= list.length) return false
        var target = (sensors.houseBoxCamera || "tortoise_camera").toLowerCase()
        if (target.length === 0) return false
        var sn = (list[idx].streamName || "").toLowerCase()
        var nm = (list[idx].name || "").toLowerCase()
        return sn === target || nm === target || (sn.length > 0 && sn.indexOf(target) >= 0) || (nm.length > 0 && nm.indexOf(target) >= 0)
    }

    readonly property string preferredPipCorner: (activePipConfig && activePipConfig.corner) ? activePipConfig.corner : "top-right"
    readonly property string preferredActivityCorner: (window.channelOverlays && window.channelOverlays.activity && window.channelOverlays.activity.corner)
        ? String(window.channelOverlays.activity.corner) : "bottom-left"
    readonly property string preferredBioCorner: (window.channelOverlays && window.channelOverlays.bio && window.channelOverlays.bio.corner)
        ? String(window.channelOverlays.bio.corner) : "bottom-right"
    readonly property string preferredCountdownPosition: (window.channelOverlays && window.channelOverlays.countdown && window.channelOverlays.countdown.position)
        ? String(window.channelOverlays.countdown.position) : "top-center"
    readonly property string preferredWatermarkCorner: (window.channelOverlays && window.channelOverlays.watermark && window.channelOverlays.watermark.corner)
        ? String(window.channelOverlays.watermark.corner) : "top-right"
    readonly property bool avoidTortoiseOverlays: settings.avoidTortoiseOverlays

    property string resolvedPipCorner: "top-right"
    property string resolvedNewsPlacement: "bottom-full"
    property string resolvedActivityCorner: "bottom-left"
    property string resolvedBioCorner: "bottom-right"
    property string resolvedCountdownPosition: "top-center"
    property string resolvedWatermarkCorner: "top-right"
    property double pipReturnClearSinceMs: 0
    property double newsReturnClearSinceMs: 0
    property double activityReturnClearSinceMs: 0
    property double bioReturnClearSinceMs: 0
    property double countdownReturnClearSinceMs: 0
    property double watermarkReturnClearSinceMs: 0

    function rectOverlapArea(a, b) {
        if (!a || !b || a.w <= 0 || a.h <= 0 || b.w <= 0 || b.h <= 0) return 0
        var ox = Math.max(0, Math.min(a.x + a.w, b.x + b.w) - Math.max(a.x, b.x))
        var oy = Math.max(0, Math.min(a.y + a.h, b.y + b.h) - Math.max(a.y, b.y))
        return ox * oy
    }

    function rectCenterDist(a, b) {
        var dx = (a.x + a.w * 0.5) - (b.x + b.w * 0.5)
        var dy = (a.y + a.h * 0.5) - (b.y + b.h * 0.5)
        return Math.sqrt(dx * dx + dy * dy)
    }

    function computeMidSideSlot(side, itemKey, overrideHeight) {
        var ph = 1080
        var edge = 32
        var gap = 32
        var botOff = (typeof tickerOverlay !== "undefined" && tickerOverlay && tickerOverlay.shouldShow) ? 46 : 0
        var isLeft = (side === "left")
        var topZone = isLeft ? "top-left" : "top-right"
        var midZone = isLeft ? "mid-left" : "mid-right"
        var botZone = isLeft ? "bottom-left" : "bottom-right"

        var hasTop = false
        var maxTopBottom = edge
        var hasBottom = false
        var minBottomTop = ph - botOff - edge
        var midList = []

        function considerTop(h) {
            if (h > 0) {
                hasTop = true
                maxTopBottom = Math.max(maxTopBottom, edge + h)
            }
        }
        function considerBottom(h) {
            if (h > 0) {
                hasBottom = true
                minBottomTop = Math.min(minBottomTop, ph - botOff - edge - h)
            }
        }
        function considerItem(key, isOn, zone, natH, actualH) {
            var effNatH = (key === itemKey && overrideHeight > 0) ? overrideHeight : natH
            var effActH = actualH > 0 ? actualH : effNatH
            if (key === itemKey) {
                if (effNatH > 0) midList.push({ key: key, h: effNatH })
                return
            }
            if (!isOn) return
            if (zone === topZone || zone === "top-full") {
                considerTop(effActH)
            } else if (zone === botZone || zone === "bottom-full") {
                considerBottom(effActH)
            } else if (zone === midZone && effNatH > 0) {
                midList.push({ key: key, h: effNatH })
            }
        }

        // Fixed top-left HUD & top-right warning pill
        if (isLeft && settings.showEnvironmentalOverlay && typeof plcCornerHud !== "undefined" && plcCornerHud) {
            considerTop(plcCornerHud.height)
        }
        if (!isLeft && typeof warningPill !== "undefined" && warningPill && warningPill.visible) {
            considerTop(warningPill.height)
        }

        // All movable overlays in consistent vertical rail order
        if (typeof pipOverlay !== "undefined" && pipOverlay) {
            considerItem("pip", pipOverlay.shouldShow, pipOverlay.corner, pipOverlay.naturalHeight, pipOverlay.height)
        }
        if (typeof newsOverlay !== "undefined" && newsOverlay) {
            considerItem("news", newsOverlay.active, newsOverlay.placement, newsOverlay.naturalHeight, newsOverlay.height)
        }
        if (typeof bioCardOverlay !== "undefined" && bioCardOverlay) {
            considerItem("bio", bioCardOverlay.shouldShow, bioCardOverlay.corner, bioCardOverlay.naturalHeight, bioCardOverlay.height)
        }
        if (typeof activityLogOverlay !== "undefined" && activityLogOverlay) {
            considerItem("activity", activityLogOverlay.active, activityLogOverlay.corner, activityLogOverlay.naturalHeight, activityLogOverlay.height)
        }
        if (typeof countdownOverlay !== "undefined" && countdownOverlay) {
            considerItem("countdown", countdownOverlay.active, countdownOverlay.position, countdownOverlay.naturalHeight, countdownOverlay.height)
        }
        if (typeof watermarkOverlay !== "undefined" && watermarkOverlay) {
            considerItem("watermark", watermarkOverlay.active, watermarkOverlay.corner, watermarkOverlay.naturalHeight, watermarkOverlay.height)
        }

        var topBound = hasTop ? (maxTopBottom + gap) : edge
        var botBound = hasBottom ? (minBottomTop - gap) : (ph - botOff - edge)
        var rawAvailSpan = botBound - topBound
        var availSpan = Math.max(60, rawAvailSpan)
        var n = midList.length
        if (n === 0) return { y: Math.round(topBound), h: -1, availSpan: Math.round(rawAvailSpan) }

        // Case 1: Sandwiched between top & bottom items -> fill the exact grid cell(s)
        // so the gap above and below is ALWAYS exactly 32px (never collapses, never overflows).
        if (hasTop && hasBottom) {
            var totalGaps = gap * (n - 1)
            var baseH = Math.max(60, Math.floor((availSpan - totalGaps) / n))
            var curGridY = topBound
            for (var g = 0; g < n; ++g) {
                var cellH = (g === n - 1) ? Math.max(60, botBound - curGridY) : baseH
                if (midList[g].key === itemKey) {
                    return { y: Math.round(curGridY), h: Math.round(cellH), availSpan: Math.round(rawAvailSpan) }
                }
                curGridY += cellH + gap
            }
            return { y: Math.round(topBound), h: Math.round(availSpan), availSpan: Math.round(rawAvailSpan) }
        }

        // Cases 2-4: Open on top, bottom, or both -> stack with exact 32px gap, clamping to bounds
        var midTotalH = 0
        for (var i = 0; i < n; ++i) {
            midTotalH += midList[i].h
            if (i > 0) midTotalH += gap
        }
        var clamped = midTotalH > availSpan
        var startY = topBound
        if (hasTop && !hasBottom) {
            startY = topBound
        } else if (!hasTop && hasBottom) {
            startY = clamped ? topBound : (botBound - midTotalH)
        } else {
            startY = clamped ? topBound : (topBound + (availSpan - midTotalH) * 0.5)
        }

        var curY = startY
        for (var j = 0; j < n; ++j) {
            var itemH = clamped ? Math.max(60, Math.floor((availSpan - gap * (n - 1)) / n)) : midList[j].h
            if (midList[j].key === itemKey) {
                return { y: Math.round(curY), h: clamped ? Math.round(itemH) : -1, availSpan: Math.round(rawAvailSpan) }
            }
            curY += itemH + gap
        }
        return { y: Math.round(startY), h: -1, availSpan: Math.round(rawAvailSpan) }
    }

    function pipRectForZone(zone) {
        var pw = 1920
        var ph = 1080
        var edge = 32
        var w = (typeof pipOverlay !== "undefined" && pipOverlay) ? Math.max(200, pipOverlay.width) : 545
        var h = (typeof pipOverlay !== "undefined" && pipOverlay) ? Math.max(150, pipOverlay.naturalHeight) : 320
        var rx = pw - w - edge
        if (zone === "top-left" || zone === "mid-left" || zone === "bottom-left") rx = edge
        else if (zone === "top-center" || zone === "bottom-center") rx = Math.round((pw - w) * 0.5)
        var ry = edge
        var rh = h
        var botOff = (typeof tickerOverlay !== "undefined" && tickerOverlay && tickerOverlay.shouldShow) ? 46 : 0
        if (zone === "mid-left" || zone === "mid-right") {
            var slot = computeMidSideSlot(zone === "mid-left" ? "left" : "right", "pip", h)
            ry = slot.y
            if (slot.h > 0) rh = slot.h
            return { x: rx, y: ry, w: w, h: rh, fits: slot.availSpan >= h }
        } else if (zone === "bottom-left" || zone === "bottom-center" || zone === "bottom-right") {
            ry = ph - h - edge - botOff
        }
        return { x: rx, y: ry, w: w, h: rh, fits: true }
    }

    function newsRectForZone(zone, hasTopRightPip) {
        var pw = 1920
        var ph = 1080
        var edge = 32
        var sf = breakingNewsSize === "small" ? 0.80 : (breakingNewsSize === "large" ? 1.22 : 1.0)
        var stdW = breakingNewsSize === "small" ? 420 : (breakingNewsSize === "large" ? 760 : 545)
        var maxFull = pw - edge * 2
        var w = maxFull
        if (zone === "bottom-full" || zone === "top-full") {
            w = maxFull
        } else if (zone === "top-center") {
            var rightPad = hasTopRightPip ? 605 : edge
            var availTop = Math.max(360, pw - 605 - rightPad)
            w = Math.min(stdW, availTop)
        } else {
            w = Math.min(maxFull, stdW)
        }
        var h = (typeof newsOverlay !== "undefined" && newsOverlay) ? Math.max(90, newsOverlay.naturalHeight) : Math.round(135 * sf)
        var rx = Math.round((pw - w) * 0.5)
        if (zone === "bottom-full" || zone === "top-full" || zone === "top-left" || zone === "mid-left" || zone === "bottom-left") {
            rx = edge
        } else if (zone === "top-right" || zone === "mid-right" || zone === "bottom-right") {
            rx = pw - w - edge
        } else if (zone === "top-center") {
            var rightPad2 = hasTopRightPip ? 605 : edge
            var availTop2 = Math.max(w, pw - 605 - rightPad2)
            rx = Math.round(605 + (availTop2 - w) * 0.5)
        }
        var botOff = (typeof tickerOverlay !== "undefined" && tickerOverlay && tickerOverlay.shouldShow) ? 46 : 0
        var ry = ph - h - edge - botOff
        var rh = h
        if (zone === "top-full" || zone === "top-left" || zone === "top-center" || zone === "top-right") {
            ry = edge
        } else if (zone === "mid-left" || zone === "mid-right") {
            var slot = computeMidSideSlot(zone === "mid-left" ? "left" : "right", "news", h)
            ry = slot.y
            if (slot.h > 0) rh = slot.h
        }
        return { x: rx, y: ry, w: w, h: rh }
    }

    function paddedObstacle(r) {
        if (!r || r.w <= 0 || r.h <= 0) return null
        return { x: r.x - 16, y: r.y - 16, w: r.w + 32, h: r.h + 32 }
    }

    function widgetRectForZone(itemKey, zone, w, h) {
        var pw = 1920
        var ph = 1080
        var edge = 32
        var botOff = (typeof tickerOverlay !== "undefined" && tickerOverlay && tickerOverlay.shouldShow) ? 46 : 0
        var isMidZ = (zone === "mid-left" || zone === "mid-right")
        var rw = (itemKey === "countdown" && isMidZ) ? 545 : w
        var rx = Math.round((pw - rw) * 0.5)
        if (zone === "top-left" || zone === "mid-left" || zone === "bottom-left") {
            rx = edge
        } else if (zone === "top-right" || zone === "mid-right" || zone === "bottom-right") {
            rx = pw - rw - edge
        }
        var ry = edge
        var rh = h
        if (isMidZ) {
            var slot = computeMidSideSlot(zone === "mid-left" ? "left" : "right", itemKey, h)
            ry = slot.y
            if (slot.h > 0) rh = slot.h
            return { x: rx, y: ry, w: rw, h: rh, fits: slot.availSpan >= h }
        } else if (zone === "bottom-left" || zone === "bottom-center" || zone === "bottom-right") {
            ry = ph - h - edge - botOff
        }
        return { x: rx, y: ry, w: rw, h: rh, fits: true }
    }

    function tortoiseRectPadded(pad) {
        var x1 = Math.max(0, Math.min(100, sensors.houseBoxX1)) / 100.0 * 1920.0
        var y1 = Math.max(0, Math.min(100, sensors.houseBoxY1)) / 100.0 * 1080.0
        var x2 = Math.max(0, Math.min(100, sensors.houseBoxX2)) / 100.0 * 1920.0
        var y2 = Math.max(0, Math.min(100, sensors.houseBoxY2)) / 100.0 * 1080.0
        if (x2 <= x1 + 4 || y2 <= y1 + 4) {
            var cx = Math.max(0, Math.min(100, sensors.houseBoxCx)) / 100.0 * 1920.0
            var cy = Math.max(0, Math.min(100, sensors.houseBoxCy)) / 100.0 * 1080.0
            x1 = cx - 90; x2 = cx + 90; y1 = cy - 70; y2 = cy + 70
        }
        return { x: x1 - pad, y: y1 - pad, w: (x2 - x1) + pad * 2, h: (y2 - y1) + pad * 2 }
    }

    // Unified tortoise avoidance for PiP, Breaking News, and corner/side widgets.
    // Items placed in corners ONLY move to another unoccupied corner (never to mid-left/mid-right).
    // Items placed in mid-left / mid-right may move to an unoccupied corner OR the opposite side's
    // middle slot (mid-right / mid-left) when all corners are taken or covered by Pickle.
    function resolveCornerAvoidance(curZone, returnClearSinceMs, prefZone, isActive, rectFn, obstacles, tRect, tHyst, hasBox, immediate, now, dwellMs) {
        if (!window.avoidTortoiseOverlays || !isActive) {
            return { zone: prefZone, returnClearSinceMs: 0 }
        }
        if (!hasBox) {
            if (immediate || curZone === prefZone) {
                return { zone: prefZone, returnClearSinceMs: 0 }
            }
            if (returnClearSinceMs <= 0) {
                return { zone: curZone, returnClearSinceMs: now }
            }
            if (now - returnClearSinceMs >= dwellMs) {
                return { zone: prefZone, returnClearSinceMs: 0 }
            }
            return { zone: curZone, returnClearSinceMs: returnClearSinceMs }
        }

        var corners = ["bottom-right", "bottom-left", "top-right", "top-left"]
        var isPrefMid = (prefZone === "mid-left" || prefZone === "mid-right")
        var candidates = isPrefMid
            ? ["bottom-right", "bottom-left", "top-right", "top-left", "mid-right", "mid-left"]
            : corners
        var prefR = rectFn(prefZone)
        var effectiveCur = curZone || prefZone
        var curR = rectFn(effectiveCur)

        if (rectOverlapArea(prefR, tHyst) === 0) {
            if (immediate || effectiveCur === prefZone) {
                return { zone: prefZone, returnClearSinceMs: 0 }
            }
            if (returnClearSinceMs <= 0) {
                return { zone: effectiveCur, returnClearSinceMs: now }
            }
            if (now - returnClearSinceMs >= dwellMs) {
                return { zone: prefZone, returnClearSinceMs: 0 }
            }
            return { zone: effectiveCur, returnClearSinceMs: returnClearSinceMs }
        }

        var obstacleOverlap = function(r) {
            var sum = 0
            for (var k = 0; k < obstacles.length; k++) {
                if (obstacles[k]) sum += rectOverlapArea(r, obstacles[k])
            }
            return sum
        }

        var curAllowed = candidates.indexOf(effectiveCur) >= 0
        var curFits = (curR.fits === undefined) ? true : !!curR.fits
        var curBlocked = (effectiveCur !== prefZone && (!curAllowed || !curFits))
            || rectOverlapArea(curR, tRect) > 0
            || (effectiveCur !== prefZone && obstacleOverlap(curR) > 0)

        if (!curBlocked && !immediate) {
            return { zone: effectiveCur, returnClearSinceMs: 0 }
        }
        if (effectiveCur === prefZone && rectOverlapArea(prefR, tRect) === 0) {
            return { zone: prefZone, returnClearSinceMs: 0 }
        }

        // Only move to an unoccupied slot (never stack on top of HUD / PiP / another widget).
        // For mid-side items, prefer an empty tortoise-free corner first, then the opposite mid-side slot.
        var bestFreeZ = ""
        var bestFreeR = null
        var bestFreeScore = 1e18
        for (var i = 0; i < candidates.length; i++) {
            var z = candidates[i]
            var r = rectFn(z)
            if (r.fits === false) continue
            if (obstacleOverlap(r) > 0) continue
            var isMidPenalty = (z === "mid-left" || z === "mid-right") ? 5000.0 : 0.0
            var score = rectOverlapArea(r, tRect) * 100.0
                      + isMidPenalty
                      + rectCenterDist(r, prefR) * 0.05
                      + (z === prefZone ? -15 : 0)
            if (score < bestFreeScore) {
                bestFreeScore = score
                bestFreeZ = z
                bestFreeR = r
            }
        }
        if (bestFreeZ.length > 0) {
            var prefTortOverlap = rectOverlapArea(prefR, tRect)
            var bestTortOverlap = rectOverlapArea(bestFreeR, tRect)
            if (bestTortOverlap < prefTortOverlap || obstacleOverlap(prefR) > 0) {
                return { zone: bestFreeZ, returnClearSinceMs: 0 }
            }
        }
        return { zone: prefZone, returnClearSinceMs: 0 }
    }

    function resolveAvoidanceZones(immediate) {
        var now = Date.now()
        var dwellMs = 1500
        var prefPip = window.preferredPipCorner
        var prefNews = window.activeBreakingNewsPosition
        var prefAct = window.preferredActivityCorner
        var prefBio = window.preferredBioCorner
        var prefCd = window.preferredCountdownPosition
        var prefWm = window.preferredWatermarkCorner
        var hasBox = window.activeCameraMatchesHouseBox && sensors.hasHouseBox

        var hudRect = (settings.showEnvironmentalOverlay && typeof plcCornerHud !== "undefined" && plcCornerHud)
            ? { x: 16, y: 16, w: Math.max(545, plcCornerHud.width) + 32, h: Math.max(240, plcCornerHud.height) + 32 }
            : null

        var pipActive = !!(activePipConfig && activePipConfig.enabled && activePipConfig.sourceStream)
        var newsActive = window.breakingNewsEnabled && window.breakingNewsHeadline.length > 0
        var actActive = !!(typeof activityLogOverlay !== "undefined" && activityLogOverlay && activityLogOverlay.active)
        var bioActive = !!(typeof bioCardOverlay !== "undefined" && bioCardOverlay && bioCardOverlay.shouldShow)
        var cdActive = !!(typeof countdownOverlay !== "undefined" && countdownOverlay && countdownOverlay.active)
        var wmActive = !!(typeof watermarkOverlay !== "undefined" && watermarkOverlay && watermarkOverlay.active)

        var actW = (typeof activityLogOverlay !== "undefined" && activityLogOverlay) ? Math.max(200, activityLogOverlay.width) : 545
        var actH = (typeof activityLogOverlay !== "undefined" && activityLogOverlay) ? Math.max(72, activityLogOverlay.naturalHeight) : 120
        var bioW = (typeof bioCardOverlay !== "undefined" && bioCardOverlay) ? Math.max(200, bioCardOverlay.width) : 545
        var bioH = (typeof bioCardOverlay !== "undefined" && bioCardOverlay) ? Math.max(130, bioCardOverlay.naturalHeight) : 180
        var cdW = (typeof countdownOverlay !== "undefined" && countdownOverlay) ? Math.max(180, countdownOverlay.naturalWidth) : 280
        var cdH = (typeof countdownOverlay !== "undefined" && countdownOverlay) ? Math.max(60, countdownOverlay.naturalHeight) : 64
        var wmW = (typeof watermarkOverlay !== "undefined" && watermarkOverlay) ? Math.max(140, watermarkOverlay.width) : 220
        var wmH = (typeof watermarkOverlay !== "undefined" && watermarkOverlay) ? Math.max(48, watermarkOverlay.naturalHeight) : 64

        var newsHint = newsActive ? paddedObstacle(newsRectForZone(resolvedNewsPlacement || prefNews, (resolvedPipCorner || prefPip) === "top-right")) : null
        var actHint = actActive ? paddedObstacle(widgetRectForZone("activity", resolvedActivityCorner || prefAct, actW, actH)) : null
        var bioHint = bioActive ? paddedObstacle(widgetRectForZone("bio", resolvedBioCorner || prefBio, bioW, bioH)) : null
        var cdHint = cdActive ? paddedObstacle(widgetRectForZone("countdown", resolvedCountdownPosition || prefCd, cdW, cdH)) : null
        var wmHint = wmActive ? paddedObstacle(widgetRectForZone("watermark", resolvedWatermarkCorner || prefWm, wmW, wmH)) : null

        var tRect = hasBox ? tortoiseRectPadded(24) : null
        var tHyst = hasBox ? tortoiseRectPadded(64) : null

        // 1. Resolve PiP
        var pipRes = resolveCornerAvoidance(
            resolvedPipCorner, pipReturnClearSinceMs, prefPip, pipActive,
            function(z) { return pipRectForZone(z) },
            [hudRect, newsHint, actHint, bioHint, cdHint, wmHint], tRect, tHyst, hasBox, immediate, now, dwellMs
        )
        resolvedPipCorner = pipRes.zone
        pipReturnClearSinceMs = pipRes.returnClearSinceMs
        var effPip = pipActive ? paddedObstacle(pipRectForZone(resolvedPipCorner)) : null
        var effTopRightPip = pipActive && resolvedPipCorner === "top-right"

        // 2. Resolve Breaking News
        var newsRes = resolveCornerAvoidance(
            resolvedNewsPlacement, newsReturnClearSinceMs, prefNews, newsActive,
            function(z) { return newsRectForZone(z, effTopRightPip) },
            [hudRect, effPip, actHint, bioHint, cdHint, wmHint], tRect, tHyst, hasBox, immediate, now, dwellMs
        )
        resolvedNewsPlacement = newsRes.zone
        newsReturnClearSinceMs = newsRes.returnClearSinceMs
        var effNews = newsActive ? paddedObstacle(newsRectForZone(resolvedNewsPlacement, effTopRightPip)) : null

        // 3. Resolve Today's Activity Log
        var actRes = resolveCornerAvoidance(
            resolvedActivityCorner, activityReturnClearSinceMs, prefAct, actActive,
            function(z) { return widgetRectForZone("activity", z, actW, actH) },
            [hudRect, effPip, effNews, bioHint, cdHint, wmHint], tRect, tHyst, hasBox, immediate, now, dwellMs
        )
        resolvedActivityCorner = actRes.zone
        activityReturnClearSinceMs = actRes.returnClearSinceMs
        var effAct = actActive ? paddedObstacle(widgetRectForZone("activity", resolvedActivityCorner, actW, actH)) : null

        // 4. Resolve Sulcata Fact / Bio Card
        var bioRes = resolveCornerAvoidance(
            resolvedBioCorner, bioReturnClearSinceMs, prefBio, bioActive,
            function(z) { return widgetRectForZone("bio", z, bioW, bioH) },
            [hudRect, effPip, effNews, effAct, cdHint, wmHint], tRect, tHyst, hasBox, immediate, now, dwellMs
        )
        resolvedBioCorner = bioRes.zone
        bioReturnClearSinceMs = bioRes.returnClearSinceMs
        var effBio = bioActive ? paddedObstacle(widgetRectForZone("bio", resolvedBioCorner, bioW, bioH)) : null

        // 5. Resolve Countdown Pill
        var cdRes = resolveCornerAvoidance(
            resolvedCountdownPosition, countdownReturnClearSinceMs, prefCd, cdActive,
            function(z) { return widgetRectForZone("countdown", z, cdW, cdH) },
            [hudRect, effPip, effNews, effAct, effBio, wmHint], tRect, tHyst, hasBox, immediate, now, dwellMs
        )
        resolvedCountdownPosition = cdRes.zone
        countdownReturnClearSinceMs = cdRes.returnClearSinceMs
        var effCd = cdActive ? paddedObstacle(widgetRectForZone("countdown", resolvedCountdownPosition, cdW, cdH)) : null

        // 6. Resolve Channel Watermark
        var wmRes = resolveCornerAvoidance(
            resolvedWatermarkCorner, watermarkReturnClearSinceMs, prefWm, wmActive,
            function(z) { return widgetRectForZone("watermark", z, wmW, wmH) },
            [hudRect, effPip, effNews, effAct, effBio, effCd], tRect, tHyst, hasBox, immediate, now, dwellMs
        )
        resolvedWatermarkCorner = wmRes.zone
        watermarkReturnClearSinceMs = wmRes.returnClearSinceMs
    }

    onPreferredPipCornerChanged: resolveAvoidanceZones(true)
    onPreferredActivityCornerChanged: resolveAvoidanceZones(true)
    onPreferredBioCornerChanged: resolveAvoidanceZones(true)
    onPreferredCountdownPositionChanged: resolveAvoidanceZones(true)
    onPreferredWatermarkCornerChanged: resolveAvoidanceZones(true)
    onAvoidTortoiseOverlaysChanged: resolveAvoidanceZones(true)
    onActivePipConfigChanged: resolveAvoidanceZones(true)
    onActiveBreakingNewsPositionChanged: resolveAvoidanceZones(true)
    onBreakingNewsSizeChanged: resolveAvoidanceZones(true)
    onActiveCameraKeyChanged: resolveAvoidanceZones(true)

    Connections {
        target: settings
        function onShowEnvironmentalOverlayChanged() { window.resolveAvoidanceZones(true) }
        function onShowHudHeaderChanged() { window.resolveAvoidanceZones(true) }
    }

    Connections {
        target: sensors
        function onHudTelemetryChanged() { window.resolveAvoidanceZones(false) }
    }

    Timer {
        id: avoidanceDwellTimer
        interval: 500
        repeat: true
        running: (window.resolvedPipCorner !== window.preferredPipCorner) ||
                 (window.resolvedNewsPlacement !== window.activeBreakingNewsPosition) ||
                 (window.resolvedActivityCorner !== window.preferredActivityCorner) ||
                 (window.resolvedBioCorner !== window.preferredBioCorner) ||
                 (window.resolvedCountdownPosition !== window.preferredCountdownPosition) ||
                 (window.resolvedWatermarkCorner !== window.preferredWatermarkCorner)
        onTriggered: window.resolveAvoidanceZones(false)
    }

    property var enabledLocalCameraIndices: {
        var list = []
        if (cameraManager.cameraCount > 0 && settings.localCamera0Enabled) {
            list.push(0)
        }
        if (cameraManager.cameraCount > 1 && settings.localCamera1Enabled) {
            list.push(1)
        }
        return list
    }

    property var activeLocalCamera: localCameraRepeater.count > 0 ? localCameraRepeater.itemAt(0) : null
    property int activeCameraIndex: cameraSwitcher.currentIndex
    property string webMaskPeekKey: ""
    property bool activeCameraIsYard: {
        var list = window.activeCameras
        var idx = cameraSwitcher.currentIndex
        if (idx < 0 || idx >= list.length) {
            return false
        }
        var hay = ((list[idx].title || "") + " " + (list[idx].name || "") + " " + (list[idx].streamName || "")).toLowerCase()
        return hay.indexOf("yard") >= 0 || hay.indexOf("outdoor") >= 0 || hay.indexOf("porch") >= 0 || hay.indexOf("pen") >= 0
    }
    property string activeCameraKey: {
        var list = window.activeCameras
        var idx = cameraSwitcher.currentIndex
        if (idx < 0 || idx >= list.length) {
            return ""
        }
        return list[idx].name || ""
    }
    function getActiveCameraFps() {
        var idx = cameraSwitcher.currentIndex
        var localCount = localCameraRepeater.count
        if (idx < 0) return 0.0
        if (idx < localCount) {
            var lc = localCameraRepeater.itemAt(idx)
            return (lc && lc.measuredFramerate) ? Number(lc.measuredFramerate) : 0.0
        }
        var rc = remoteStreamRepeater.itemAt(idx - localCount)
        return (rc && rc.measuredFps) ? Number(rc.measuredFps) : 0.0
    }
    function getActiveCameraDecInFps() {
        var idx = cameraSwitcher.currentIndex
        var localCount = localCameraRepeater.count
        if (idx < localCount) return getActiveCameraFps()
        var rc = remoteStreamRepeater.itemAt(idx - localCount)
        return (rc && rc.decInFps) ? Number(rc.decInFps) : 0.0
    }
    function getActiveCameraDecOutFps() {
        var idx = cameraSwitcher.currentIndex
        var localCount = localCameraRepeater.count
        if (idx < localCount) return getActiveCameraFps()
        var rc = remoteStreamRepeater.itemAt(idx - localCount)
        return (rc && rc.decOutFps) ? Number(rc.decOutFps) : 0.0
    }
    property var activePipConfig: {
        var _rev = go2rtc.pipRevision
        if (!activeCameraKey || activeCameraKey.length === 0) {
            return { enabled: false, sourceStream: "", corner: "top-right", sizePercent: 24, label: "" }
        }
        return go2rtc.pipConfigFor(activeCameraKey)
    }
    property var activeCameras: {
        var _metaRefresh = go2rtc.filteredStreams
        var list = []
        var idx = 0
        for (var i = 0; i < window.enabledLocalCameraIndices.length; i++) {
            var camIdx = window.enabledLocalCameraIndices[i]
            var desc = camIdx < cameraManager.availableCameras.length ? cameraManager.availableCameras[camIdx] : ""
            list.push({
                index: idx++,
                name: "local_" + camIdx,
                title: "Local Camera " + camIdx,
                detail: desc.length > 0 ? desc : "Local",
                kind: "local"
            })
        }
        for (var j = 0; j < go2rtc.activeStreams.length; j++) {
            var sName = go2rtc.activeStreams[j]
            list.push({
                index: idx++,
                name: go2rtc.groupKeyFor(sName),
                streamName: sName,
                title: go2rtc.displayNameFor(sName),
                detail: go2rtc.detailFor(sName),
                kind: "remote"
            })
        }
        return list
    }

    function openMaskEditor(camIndex, camKey, camTitle) {
        selectCameraIndex(camIndex)
        if (settingsPopupLoader.item) {
            settingsPopupLoader.item.visible = false
        }
        if (maskEditorLoader.item) {
            maskEditorLoader.item.cameraKey = camKey
            maskEditorLoader.item.cameraTitle = camTitle
            maskEditorLoader.item.visible = true
        }
    }

    function selectCameraIndex(idx) {
        if (cameraSwitcher.count <= 0) {
            return
        }
        if (idx < 0) {
            idx = 0
        }
        if (idx >= cameraSwitcher.count) {
            idx = cameraSwitcher.count - 1
        }
        cameraSwitcher.currentIndex = idx
        var list = window.activeCameras
        if (idx >= 0 && idx < list.length) {
            settings.activeCameraKey = list[idx].name
            settings.sync()
            sensors.notifyCameraSelected(list[idx].title)
        }
    }

    function restoreSavedCamera() {
        var list = window.activeCameras
        if (list.length <= 0) {
            return
        }
        var targetIdx = -1
        var saved = settings.activeCameraKey || ""
        if (saved.length > 0) {
            for (var i = 0; i < list.length; i++) {
                if (list[i].name === saved || list[i].streamName === saved) {
                    targetIdx = i
                    break
                }
            }
        }
        if (targetIdx < 0) {
            targetIdx = (cameraSwitcher.currentIndex >= 0 && cameraSwitcher.currentIndex < list.length)
                ? cameraSwitcher.currentIndex : 0
            // Never overwrite a saved camera key before go2rtc finishes populating all streams
            if (saved.length === 0) {
                settings.activeCameraKey = list[targetIdx].name
                settings.sync()
            }
        }
        if (targetIdx < cameraSwitcher.count && cameraSwitcher.currentIndex !== targetIdx) {
            cameraSwitcher.currentIndex = targetIdx
        }
    }

    function syncHaCameraOptions() {
        var list = window.activeCameras
        var titles = []
        for (var i = 0; i < list.length; i++) {
            titles.push(list[i].title)
        }
        var activeTitle = (cameraSwitcher.currentIndex >= 0 && cameraSwitcher.currentIndex < titles.length)
            ? titles[cameraSwitcher.currentIndex] : ""
        sensors.syncCameraOptions(titles, activeTitle)
    }

    onActiveCamerasChanged: {
        restoreSavedCamera()
        syncHaCameraOptions()
    }

    function execLater(contextObject, delay, callback, args) {
        var timer = Qt.createQmlObject("import QtQml; Timer { }", contextObject);
        timer.interval = delay === undefined ? 100 : delay
        timer.repeat = false
        timer.triggered.connect(() => {
                                    callback(args)
                                    timer.destroy()
                                })
        timer.start()
    }

    Settings {
        id: homeAssistantSettings
        objectName: "homeAssistantSettings"

        category: "homeassistant"

        property bool enabled: false
        property bool mdns: true
        property string heaterPowerEntity: ""
        property string heaterSwitchEntity: ""
        property string lightPowerEntity: ""
        property string lightSwitchEntity: ""
        property string temperatureEntity: ""
        property string humidityEntity: ""
        property string indoorTemperatureEntity: ""
        property string indoorHumidityEntity: ""
        property string thermalImageEntity: ""
        property string messageEntity: ""

        // Variant A PLC Corner HUD entities
        property string houseTempEntity: "sensor.tortoise_plc_effective_temperature"
        property string houseHumidityEntity: "sensor.tortoise_plc_humidity"
        property string thermostatEntity: "climate.tortoise_plc_tortoise_thermostat"
        property string uvSwitchEntity: "switch.tortoise_plc_uv_light"
        property string fanEntity: ""
        property string floorTempEntity: "sensor.p1_center_temperature"
        property string shellTempEntity: "sensor.tortoise_shell_temperature"
        property string shellValidEntity: "binary_sensor.tortoise_shell_valid"
        property string houseBoxEntity: "sensor.tortoise_house_box"
        property string thermalPositionEntity: "sensor.tortoise_thermal_position"
        property string thermalCameraInUseEntity: "sensor.esp32_p4_dev_kit_thermal_camera_in_use"
        property string yardTempEntity: "sensor.back_porch_sensor_temperature"
        property string yardHumidityEntity: "sensor.back_porch_sensor_humidity"
        property string weatherEntity: "weather.home"
    }

    Settings {
        id: bleSettings

        category: "ble"

        property bool enabled: false
        property string heaterAddress: ""
        property string lightAddress: ""
        property string temperatureAddress: ""
        property string humidityAddress: ""
        property string indoorTemperatureAddress: ""
        property string indoorHumidityAddress: ""
        property string thermalImageAddress: ""
    }
    
    Settings {
        id: settings
        objectName: "appSettings"

        property bool notificationsEnabled: false
        property bool buzzerEnabled: false
        property bool showTimeOverlay: true
        property bool showEnvironmentalOverlay: true
        property bool showHudHeader: true
        property bool showYardTitleWeather: false
        property bool showYardForecast: true
        property bool showTortoiseTag: true
        property bool showTortoiseBox: false
        property bool avoidTortoiseOverlays: false
        property bool showStatsOverlay: false
        property bool localCamera0Enabled: true
        property bool localCamera1Enabled: true
        property string activeCameraKey: ""

        property var breakingNewsBeginTime: 0

        property int temperatureMin: 65
        property int temperatureMax: 95

        property int humidityMin: 40
        property int humidityMax: 70

        property int indoorTemperatureMin: 65
        property int indoorTemperatureMax: 95

        property int indoorHumidityMin: 40
        property int indoorHumidityMax: 70

        property int outdoorTemperatureMin: 65
        property int outdoorTemperatureMax: 95

        property int outdoorHumidityMin: 40
        property int outdoorHumidityMax: 70

        property int lightPowerMin: 10
        property int lightPowerMax: 100

        property int heaterPowerMin: 60
        property int heaterPowerMax: 150
    }

    CameraManager {
        id: cameraManager
        objectName: "cameraManager"
    }

    Go2RtcClient {
        id: go2rtc
        objectName: "go2rtc"
    }

    MaskManager {
        id: maskManager
        objectName: "maskManager"
    }
    
    Component.onCompleted: function() {
        cameraManager.run()
        go2rtc.run()
        renderStream.run()
        sensors.run()
        openWeather.run()
        restoreSavedCamera()
        syncHaCameraOptions()
    }

    Timer {
        interval: 100; 
        running: true; 
        repeat: true
        property bool cleared: false
        onTriggered: {
             var now = (new Date).getTime();
             //if (settings.breakingNewsBeginTime - now >= 3600 * 1000) {
                // turn breaking news back off so it doesn't stick forever
                //settings.breakingNewsState = 0
                //renderStream.state = window.breaking_news_states[settings.breakingNewsState];
             //}

             if (
                 sensors.connectionState == SensorTypes.Connection.Connected
                 && sensors.heaterPowerState == SensorTypes.State.Normal
                 //&& sensors.humidifierState == SensorTypes.State.Normal
             ) {
                    if (!cleared) {
                        reTerminal.setLed(ReTerminal.Led.StaRed, false);
                        reTerminal.setLed(ReTerminal.Led.Buzzer, false);
                        warningOverlay.text = ""
                        cleared = true
                    }
            } else {
                cleared = false
            }
        }
    }

    ReTerminal {
        id: reTerminal
        objectName: "reTerminal"
    }

    OpenWeather {
        id: openWeather
    }

    Sensors {
        id: sensors
        objectName: "sensors"

        temperatureMin: settings.temperatureMin
        temperatureMax: settings.temperatureMax

        humidityMin: settings.humidityMin
        humidityMax: settings.humidityMax

        indoorTemperatureMin: settings.indoorTemperatureMin
        indoorTemperatureMax: settings.indoorTemperatureMax

        indoorHumidityMin: settings.indoorHumidityMin
        indoorHumidityMax: settings.indoorHumidityMax

        lightPowerMin: settings.lightPowerMin
        lightPowerMax: settings.lightPowerMax

        heaterPowerMin: settings.heaterPowerMin
        heaterPowerMax: settings.heaterPowerMax

        onConnectionStateChanged: function(connectionState) {
            switch (sensors.connectionState) {
                case SensorTypes.Connection.Connected:
                {
                    break;
                }
                case SensorTypes.Connection.Disconnected:
                {
                    var warningText = "Disconnected";
                    warningOverlay.text = warningText;
                    reTerminal.setLed(ReTerminal.Led.StaRed, true);
                    break;
                }
                default: {
                    break;
                }
            }
        }

        onCameraSelectRequested: function(cameraTitle) {
            var list = window.activeCameras
            var target = (cameraTitle || "").toLowerCase()
            for (var i = 0; i < list.length; i++) {
                if ((list[i].title || "").toLowerCase() === target ||
                    (list[i].name || "").toLowerCase() === target ||
                    (list[i].streamName || "").toLowerCase() === target) {
                    settings.activeCameraKey = list[i].name
                    settings.sync()
                    if (i < cameraSwitcher.count && cameraSwitcher.currentIndex !== i) {
                        cameraSwitcher.currentIndex = i
                    }
                    break
                }
            }
        }

        onHumidifierStateChanged: function(state) {
            switch (sensors.humidifierState) {
                case SensorTypes.State.Low: {
                    //var warningText = "Humidifier water low";
                    //warningOverlay.text = warningText;
                    //reTerminal.setLed(ReTerminal.Led.StaRed, true);
                    break;
                }
                default: {
                    break;
                }
            }
        }

        onHeaterPowerStateChanged: function(state) {
            switch (sensors.heaterPowerState) {
                case SensorTypes.State.Low:
                {
                    //var warningText = "Heater power low";
                    //warningOverlay.text = warningText;
                    //reTerminal.setLed(ReTerminal.Led.StaRed, true);
                    break;
                }
                case SensorTypes.State.High:
                {
                    //var warningText = "Heater power high";
                    //warningOverlay.text = warningText;
                    //reTerminal.setLed(ReTerminal.Led.StaRed, true);
                    break;
                }
                default: {
                    break;
                }
            }
        }
    }

    Shortcut {
        sequence: "A" // F1
        context: Qt.ApplicationShortcut
        onActivated: {
            window.selectCameraIndex(0)
        }
    }

    Shortcut {
        sequence: "S" // F2
        context: Qt.ApplicationShortcut
        onActivated: {
            if (cameraSwitcher.count > 1) {
                window.selectCameraIndex(1)
            }
        }
    }

    Shortcut {
        sequence: "D" // F3
        context: Qt.ApplicationShortcut
        onActivated: {
            if (cameraSwitcher.count > 2) {
                window.selectCameraIndex(2)
            } else if (cameraSwitcher.count > 0) {
                cameraSwitcher.currentIndex = (cameraSwitcher.currentIndex + 1) % cameraSwitcher.count
            }
        }
    }

    Shortcut {
        sequence: "F" // F4
        context: Qt.ApplicationShortcut
        onActivated: {
            reTerminal.setBacklightEnabled(!reTerminal.getBacklightEnabled())
        }
    }

    function togglelight() {
            // Attempt to set the state using both methods, allows for fallback if HA is
            // temporarily unavailable
            if (homeAssistantSettings.enabled) {
                if (homeAssistantSettings.lightSwitchEntity.length > 0) {
                    sensors.toggleLightState(SensorTypes.ControlType.HomeAssistant, homeAssistantSettings.lightSwitchEntity);
                } else {
                    console.log(`Warning: no Home Assistant light switch entity configured`);
                }
            }
            
            if (bleSettings.enabled) {
                if (bleSettings.lightAddress.length > 0) {
                    sensors.toggleLightState(SensorTypes.ControlType.BLE, bleSettings.lightAddress);
                } else {
                    console.log(`Warning: no Bluetooth LE light address configured`);
                }
            }
    }

    Item {
        id: rootObject
        objectName: "rootObject"
        width: (!headlessMode && Screen.width < Screen.height) ? window.height : window.width
        height: (!headlessMode && Screen.width < Screen.height) ? window.width : window.height

        transform: Rotation {
            angle: (!headlessMode && Screen.width < Screen.height) ? 90 : 0
            origin.x: window.width / 2
            origin.y: window.width / 2
        }

        Loader {
            id: settingsPopupLoader
            active: !headlessMode
            anchors.fill: parent
            z: 10
            sourceComponent: Rectangle {
                id: settingsPopup
                visible: false
                color: "transparent"

                SettingsWindow {
                    id: settingsWindow
                    anchors.fill: parent

                    onClose: function() {
                        settingsPopup.visible = false
                    }
                }
            }
        }

        Loader {
            id: maskEditorLoader
            active: !headlessMode
            anchors.fill: parent
            z: 15
            sourceComponent: MaskEditorOverlay {
                id: maskEditor
                visible: false

                onDone: {
                    maskEditor.visible = false
                    if (settingsPopupLoader.item) {
                        settingsPopupLoader.item.visible = true
                    }
                }
            }
        }

        property bool anyOverlayOpen: (settingsPopupLoader.item && settingsPopupLoader.item.visible) ||
                                      (maskEditorLoader.item && maskEditorLoader.item.visible)

        Rectangle {
            id: cameraBadge
            visible: !headlessMode && !rootObject.anyOverlayOpen && window.activeCameras.length > 0
            z: 5
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 16
            radius: 10
            color: "#CC0D1218"
            border.color: "#2C3947"
            border.width: 1
            implicitWidth: cameraBadgeRow.implicitWidth + 24
            implicitHeight: cameraBadgeRow.implicitHeight + 14

            RowLayout {
                id: cameraBadgeRow
                anchors.centerIn: parent
                spacing: 10

                Rectangle {
                    width: 8
                    height: 8
                    radius: 4
                    color: "#4CD4A4"
                }

                Text {
                    text: {
                        var list = window.activeCameras
                        var idx = cameraSwitcher.currentIndex
                        return (idx >= 0 && idx < list.length) ? list[idx].title : ""
                    }
                    color: "#F0F4F8"
                    font.pixelSize: 16
                    font.bold: true
                }

                Text {
                    visible: text.length > 0
                    text: {
                        var list = window.activeCameras
                        var idx = cameraSwitcher.currentIndex
                        return (idx >= 0 && idx < list.length) ? list[idx].detail : ""
                    }
                    color: "#98A8B8"
                    font.pixelSize: 14
                }

                Text {
                    visible: window.activeCameras.length > 1
                    text: (cameraSwitcher.currentIndex + 1) + "/" + window.activeCameras.length
                    color: "#4CD4A4"
                    font.pixelSize: 14
                    font.bold: true
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    if (cameraSwitcher.count > 1) {
                        window.selectCameraIndex((cameraSwitcher.currentIndex + 1) % cameraSwitcher.count)
                    }
                }
            }
        }

        MouseArea {
            id: renderStreamTapArea
            anchors.fill: parent
            z: 2
            enabled: !headlessMode && !rootObject.anyOverlayOpen

            onPressAndHold: function(mouse) {
                if (settingsPopupLoader.item && !settingsPopupLoader.item.visible) {
                    settingsPopupLoader.item.visible = true
                }
            }
        }

        RenderStream {
            id: renderStream
            objectName: "renderStream"

            width: 1920
            height: 1080

            layer.enabled: true
            layer.textureSize: Qt.size(
                renderStream.outputWidth > 0 ? renderStream.outputWidth : (headlessStreamWidth > 0 ? headlessStreamWidth : 1920),
                renderStream.outputHeight > 0 ? renderStream.outputHeight : (headlessStreamHeight > 0 ? headlessStreamHeight : 1080)
            )
            layer.smooth: true
            transformOrigin: Item.TopLeft
            scale: Math.min(rootObject.width / width, rootObject.height / height)

            StackLayout {
                id: cameraSwitcher
                anchors.fill: parent

                currentIndex: 0

                onCurrentIndexChanged: {
                    renderStream.forceKeyframe()
                }

                onCountChanged: {
                    if (count > 0 && currentIndex >= count) {
                        currentIndex = count - 1
                    }
                    if (count > 0 && count >= window.activeCameras.length) {
                        window.restoreSavedCamera()
                    }
                }

                Repeater {
                    id: localCameraRepeater
                    model: window.enabledLocalCameraIndices

                    CameraItem {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        cameraManager: cameraManager
                        cameraIndex: modelData

                        framerate: modelData === 0 ? 30 : 25
                        aemode: CameraItem.ExposureMode.Normal
                        afmode: CameraItem.AutoFocusMode.Manual
                        lensPosition: 0.5
                        orientation: modelData === 0 ? CameraItem.Orientation.Rotate180 : CameraItem.Orientation.Rotate0
                        forceRotate: false

                        Component.onCompleted: {
                            if (cameraManager.cameraCount > cameraIndex) {
                                run()
                            }
                        }

                        PrivacyMaskOverlay {
                            anchors.fill: parent
                            cameraKey: "local_" + modelData
                            peek: (maskEditorLoader.item !== null && maskEditorLoader.item.visible && maskEditorLoader.item.cameraKey === ("local_" + modelData) && maskEditorLoader.item.peek) ||
                                  (window.webMaskPeekKey === ("local_" + modelData))
                        }

                        StatsOverlay {
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 6
                            anchors.left: parent.left
                            anchors.leftMargin: 6
                            visible: settings.showStatsOverlay
                            measuredCameraFramerate: parent.measuredFramerate
                        }
                    }
                }

                Repeater {
                    id: remoteStreamRepeater
                    model: go2rtc.activeStreams

                    RemoteStreamView {
                        streamName: modelData
                        isActive: cameraSwitcher.currentIndex === (localCameraRepeater.count + index)
                    }
                }
            }

            PickleBubbleOverlay {
                id: pickleBubbleOverlay
                anchors.fill: parent
                z: 7
                active: !!(window.channelOverlays && window.channelOverlays.bubble && window.channelOverlays.bubble.enabled) &&
                        window.activeCameraMatchesHouseBox && sensors.hasHouseBox
                mode: (window.channelOverlays && window.channelOverlays.bubble && window.channelOverlays.bubble.mode)
                    ? String(window.channelOverlays.bubble.mode) : "thought"
                text: (window.channelOverlays && window.channelOverlays.bubble && window.channelOverlays.bubble.text)
                    ? String(window.channelOverlays.bubble.text) : ""
                x1Pct: sensors.houseBoxX1
                y1Pct: sensors.houseBoxY1
                x2Pct: sensors.houseBoxX2
                y2Pct: sensors.houseBoxY2
                cxPct: sensors.houseBoxCx
                cyPct: sensors.houseBoxCy
                videoWidth: 1920
                videoHeight: 1080
                bottomOffset: tickerOverlay.shouldShow ? 46 : 0
            }

            NewsOverlay {
                id: newsOverlay
                z: 12

                active: window.breakingNewsEnabled && window.breakingNewsHeadline.length > 0
                newsStyle: window.breakingNewsStyle
                iconName: window.breakingNewsIcon
                newsSize: window.breakingNewsSize
                kicker: window.breakingNewsKicker
                headline: window.breakingNewsHeadline
                subline: window.breakingNewsSubline
                placement: window.avoidTortoiseOverlays ? window.resolvedNewsPlacement : window.activeBreakingNewsPosition
                hasTopRightPip: pipOverlay.shouldShow && pipOverlay.corner === "top-right"
                bottomOffset: tickerOverlay.shouldShow ? 46 : 0
                readonly property var midSlot: (placement === "mid-left" || placement === "mid-right")
                    ? window.computeMidSideSlot(placement === "mid-left" ? "left" : "right", "news")
                    : ({ y: -1, h: -1 })
                customMidY: midSlot.y
                customMidH: midSlot.h
            }

            PipOverlay {
                id: pipOverlay
                z: 8
                active: !!(window.activePipConfig && window.activePipConfig.enabled && window.activePipConfig.sourceStream)
                streamName: (window.activePipConfig && window.activePipConfig.sourceStream) ? window.activePipConfig.sourceStream : ""
                corner: window.avoidTortoiseOverlays ? window.resolvedPipCorner : window.preferredPipCorner
                sizePercent: (window.activePipConfig && window.activePipConfig.sizePercent) ? window.activePipConfig.sizePercent : 24
                label: (window.activePipConfig && window.activePipConfig.label) ? window.activePipConfig.label : ""
                bottomOffset: tickerOverlay.shouldShow ? 46 : 0
                readonly property var midSlot: (corner === "mid-left" || corner === "mid-right")
                    ? window.computeMidSideSlot(corner === "mid-left" ? "left" : "right", "pip")
                    : ({ y: -1, h: -1 })
                customMidY: midSlot.y
                customMidH: midSlot.h
            }

            BioCardOverlay {
                id: bioCardOverlay
                z: 9
                active: !!(window.channelOverlays && window.channelOverlays.bio && window.channelOverlays.bio.enabled)
                corner: window.resolvedBioCorner
                onShouldShowChanged: window.resolveAvoidanceZones(true)
                cadenceMinutes: (window.channelOverlays && window.channelOverlays.bio && window.channelOverlays.bio.cadenceMinutes !== undefined)
                    ? Number(window.channelOverlays.bio.cadenceMinutes) : 10
                showSeconds: (window.channelOverlays && window.channelOverlays.bio && window.channelOverlays.bio.showSeconds !== undefined)
                    ? Number(window.channelOverlays.bio.showSeconds) : 20
                slides: window.interleaveBioSlides(
                    (window.channelOverlays && window.channelOverlays.bio && window.channelOverlays.bio.slides)
                        ? window.channelOverlays.bio.slides : [],
                    sensors.statsSlides
                )
                bottomOffset: tickerOverlay.shouldShow ? 46 : 0
                readonly property var midSlot: (corner === "mid-left" || corner === "mid-right")
                    ? window.computeMidSideSlot(corner === "mid-left" ? "left" : "right", "bio")
                    : ({ y: -1, h: -1 })
                customMidY: midSlot.y
                customMidH: midSlot.h
            }

            ActivityLogOverlay {
                id: activityLogOverlay
                z: 9
                active: !!(window.channelOverlays && window.channelOverlays.activity && window.channelOverlays.activity.enabled)
                corner: window.resolvedActivityCorner
                maxItems: (window.channelOverlays && window.channelOverlays.activity && window.channelOverlays.activity.maxItems !== undefined)
                    ? Number(window.channelOverlays.activity.maxItems) : 4
                showHeader: (window.channelOverlays && window.channelOverlays.activity && window.channelOverlays.activity.showHeader !== undefined)
                    ? !!window.channelOverlays.activity.showHeader : true
                items: sensors.activityLog
                statusText: sensors.activityStatus
                bottomOffset: tickerOverlay.shouldShow ? 46 : 0
                readonly property var midSlot: (corner === "mid-left" || corner === "mid-right")
                    ? window.computeMidSideSlot(corner === "mid-left" ? "left" : "right", "activity")
                    : ({ y: -1, h: -1 })
                customMidY: midSlot.y
                customMidH: midSlot.h
            }

            CountdownOverlay {
                id: countdownOverlay
                z: 9
                active: !!(window.channelOverlays && window.channelOverlays.countdown && window.channelOverlays.countdown.enabled)
                position: window.resolvedCountdownPosition
                iconName: (window.channelOverlays && window.channelOverlays.countdown && window.channelOverlays.countdown.icon)
                    ? String(window.channelOverlays.countdown.icon) : "lettuce"
                label: (window.channelOverlays && window.channelOverlays.countdown && window.channelOverlays.countdown.label)
                    ? String(window.channelOverlays.countdown.label) : "Next Feeding"
                targetTime: (window.channelOverlays && window.channelOverlays.countdown && window.channelOverlays.countdown.targetTime)
                    ? String(window.channelOverlays.countdown.targetTime) : "16:30"
                bottomOffset: tickerOverlay.shouldShow ? 46 : 0
                readonly property var midSlot: (position === "mid-left" || position === "mid-right")
                    ? window.computeMidSideSlot(position === "mid-left" ? "left" : "right", "countdown")
                    : ({ y: -1, h: -1 })
                customMidY: midSlot.y
                customMidH: midSlot.h
            }

            WatermarkOverlay {
                id: watermarkOverlay
                z: 9
                active: !!(window.channelOverlays && window.channelOverlays.watermark && window.channelOverlays.watermark.enabled)
                corner: window.resolvedWatermarkCorner
                title: (window.channelOverlays && window.channelOverlays.watermark && window.channelOverlays.watermark.title)
                    ? String(window.channelOverlays.watermark.title) : "PICKLE CAM"
                subtitle: (window.channelOverlays && window.channelOverlays.watermark && window.channelOverlays.watermark.subtitle)
                    ? String(window.channelOverlays.watermark.subtitle) : "LIVE TORTOISE HABITAT"
                showStatus: (window.channelOverlays && window.channelOverlays.watermark && window.channelOverlays.watermark.showStatus !== undefined)
                    ? !!window.channelOverlays.watermark.showStatus : true
                tortoiseInYard: sensors.tortoiseInYard
                uvOn: sensors.uvOn
                thermostatPreset: sensors.thermostatPreset
                bottomOffset: tickerOverlay.shouldShow ? 46 : 0
                readonly property var midSlot: (corner === "mid-left" || corner === "mid-right")
                    ? window.computeMidSideSlot(corner === "mid-left" ? "left" : "right", "watermark")
                    : ({ y: -1, h: -1 })
                customMidY: midSlot.y
                customMidH: midSlot.h
            }

            TickerOverlay {
                id: tickerOverlay
                z: 14
                active: !!(window.channelOverlays && window.channelOverlays.ticker && window.channelOverlays.ticker.enabled)
                badge: (window.channelOverlays && window.channelOverlays.ticker && window.channelOverlays.ticker.badge)
                    ? String(window.channelOverlays.ticker.badge) : "PICKLE LIVE"
                speed: (window.channelOverlays && window.channelOverlays.ticker && window.channelOverlays.ticker.speed)
                    ? String(window.channelOverlays.ticker.speed) : "normal"
                items: (window.channelOverlays && window.channelOverlays.ticker && window.channelOverlays.ticker.items)
                    ? window.channelOverlays.ticker.items : []
            }

            PlcCornerHud {
                id: plcCornerHud
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.topMargin: 32
                anchors.leftMargin: 32
                z: 10

                visible: settings.showEnvironmentalOverlay
                isYard: window.activeCameraIsYard
                showHeader: settings.showHudHeader
                showClock: settings.showTimeOverlay
                showYardTitleWeather: settings.showYardTitleWeather
                showYardForecast: settings.showYardForecast

                houseTemp: sensors.houseTemp
                hasHouseTemp: sensors.hasHouseTemp
                houseRh: sensors.houseHumidity
                hasHouseRh: sensors.hasHouseHumidity

                floorTemp: sensors.floorTemp
                hasFloorTemp: sensors.hasFloorTemp
                shellTemp: sensors.shellTemp
                hasShellTemp: sensors.hasShellTemp

                yardTemp: sensors.yardTemp
                hasYardTemp: sensors.hasYardTemp
                yardRh: sensors.yardHumidity
                hasYardRh: sensors.hasYardHumidity

                thermostatAction: sensors.thermostatAction
                preset: sensors.thermostatPreset
                targetLow: sensors.targetTempLow
                targetHigh: sensors.targetTempHigh
                fanOn: sensors.fanOn
                uvOn: sensors.uvOn
                weather: sensors.weatherCondition
                weatherRaw: sensors.weatherConditionRaw
                forecast3hCondition: sensors.forecast3hCondition
                forecast3hTemp: sensors.forecast3hTemp
                hasForecast3hTemp: sensors.hasForecast3hTemp
                hasForecast3h: sensors.hasForecast3h
                forecast6hCondition: sensors.forecast6hCondition
                forecast6hTemp: sensors.forecast6hTemp
                hasForecast6hTemp: sensors.hasForecast6hTemp
                hasForecast6h: sensors.hasForecast6h
            }

            Rectangle {
                id: warningPill
                visible: warningOverlay.text.length > 0
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: 32
                radius: 16
                color: "#CC0B0F17"
                border.color: "#88E76F6F"
                border.width: 2
                implicitWidth: warningOverlay.implicitWidth + 32
                implicitHeight: warningOverlay.implicitHeight + 16
                z: 20

                WarningOverlay {
                    id: warningOverlay
                    anchors.centerIn: parent
                    warningFontSize: 28
                    text: ""
                }
            }
        }
    }
}
