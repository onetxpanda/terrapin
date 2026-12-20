#include "overlay_layout.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include <QDateTime>
#include <QTimer>

namespace {

constexpr double kCanvasW = 1920.0;
constexpr double kCanvasH = 1080.0;
constexpr double kEdge = 32.0;
constexpr double kGap = 32.0;
constexpr double kTickerOffset = 46.0;
constexpr double kStdSideW = 545.0;
constexpr int64_t kDwellMs = 1500;

bool isMidZone(const QString &z) {
    return z == QStringLiteral("mid-left") || z == QStringLiteral("mid-right");
}

bool isTopRowZone(const QString &z) {
    return z == QStringLiteral("top-left") || z == QStringLiteral("top-center") || z == QStringLiteral("top-right");
}

bool isBottomRowZone(const QString &z) {
    return z == QStringLiteral("bottom-left") || z == QStringLiteral("bottom-center") || z == QStringLiteral("bottom-right");
}

} // namespace

QVariantMap OverlayLayout::MidSlot::toVariantMap() const {
    QVariantMap m;
    m.insert(QStringLiteral("y"), y);
    m.insert(QStringLiteral("h"), h);
    m.insert(QStringLiteral("availSpan"), availSpan);
    return m;
}

OverlayLayout::OverlayLayout(QObject *parent)
    : QObject(parent)
{
    for (int i = 0; i < ItemCount; ++i) {
        const QString def = defaultZoneFor(static_cast<ItemId>(i));
        m_resolved[i] = def;
        m_prevPreferred[i] = def;
        m_snap.items[i].preferredZone = def;
    }
}

bool OverlayLayout::zonesConflict(const QString &a, const QString &b) {
    if (a.isEmpty() || b.isEmpty()) {
        return false;
    }
    if (a == b) {
        return true;
    }
    if ((a == QStringLiteral("top-full") && isTopRowZone(b)) ||
        (b == QStringLiteral("top-full") && isTopRowZone(a))) {
        return true;
    }
    if ((a == QStringLiteral("bottom-full") && isBottomRowZone(b)) ||
        (b == QStringLiteral("bottom-full") && isBottomRowZone(a))) {
        return true;
    }
    return false;
}

QString OverlayLayout::prettyZoneLabel(const QString &z) {
    if (z == QStringLiteral("top-left")) return QStringLiteral("Top-Left");
    if (z == QStringLiteral("top-center")) return QStringLiteral("Top-Center");
    if (z == QStringLiteral("top-right")) return QStringLiteral("Top-Right");
    if (z == QStringLiteral("mid-left")) return QStringLiteral("Mid-Left");
    if (z == QStringLiteral("mid-right")) return QStringLiteral("Mid-Right");
    if (z == QStringLiteral("bottom-left")) return QStringLiteral("Bottom-Left");
    if (z == QStringLiteral("bottom-center")) return QStringLiteral("Bottom-Center");
    if (z == QStringLiteral("bottom-right")) return QStringLiteral("Bottom-Right");
    if (z == QStringLiteral("top-full")) return QStringLiteral("Top Full-Width");
    if (z == QStringLiteral("bottom-full")) return QStringLiteral("Bottom Full-Width");
    return z;
}

QString OverlayLayout::findZoneConflict(const QString &excludeKey,
                                        const QString &desiredZone,
                                        const QList<ZoneOccupancy> &items) {
    if (desiredZone.isEmpty()) {
        return {};
    }
    for (const auto &item : items) {
        if (!item.active || item.key == excludeKey || item.zone.isEmpty()) {
            continue;
        }
        if (zonesConflict(desiredZone, item.zone)) {
            return QStringLiteral("%1 is occupied by %2")
                .arg(prettyZoneLabel(desiredZone), item.label);
        }
    }
    return {};
}

double OverlayLayout::rectOverlapArea(const Rect &a, const Rect &b) {
    if (a.w <= 0.0 || a.h <= 0.0 || b.w <= 0.0 || b.h <= 0.0) {
        return 0.0;
    }
    const double ox = std::max(0.0, std::min(a.x + a.w, b.x + b.w) - std::max(a.x, b.x));
    const double oy = std::max(0.0, std::min(a.y + a.h, b.y + b.h) - std::max(a.y, b.y));
    return ox * oy;
}

double OverlayLayout::rectCenterDist(const Rect &a, const Rect &b) {
    const double dx = (a.x + a.w * 0.5) - (b.x + b.w * 0.5);
    const double dy = (a.y + a.h * 0.5) - (b.y + b.h * 0.5);
    return std::sqrt(dx * dx + dy * dy);
}

OverlayLayout::Rect OverlayLayout::paddedObstacle(const Rect &r, double pad) {
    if (r.w <= 0.0 || r.h <= 0.0) {
        return Rect{};
    }
    return Rect{r.x - pad, r.y - pad, r.w + pad * 2.0, r.h + pad * 2.0, true};
}

int OverlayLayout::itemIdFromKey(const QString &key) {
    if (key == QStringLiteral("hud")) return -2;
    if (key == QStringLiteral("pip")) return ItemPip;
    if (key == QStringLiteral("news")) return ItemNews;
    if (key == QStringLiteral("activity")) return ItemActivity;
    if (key == QStringLiteral("bio")) return ItemBio;
    if (key == QStringLiteral("countdown")) return ItemCountdown;
    if (key == QStringLiteral("watermark")) return ItemWatermark;
    return -1;
}

const char *OverlayLayout::keyFromItemId(ItemId id) {
    switch (id) {
        case ItemPip: return "pip";
        case ItemNews: return "news";
        case ItemActivity: return "activity";
        case ItemBio: return "bio";
        case ItemCountdown: return "countdown";
        case ItemWatermark: return "watermark";
        default: return "";
    }
}

QString OverlayLayout::defaultZoneFor(ItemId id) {
    switch (id) {
        case ItemPip: return QStringLiteral("top-right");
        case ItemNews: return QStringLiteral("bottom-full");
        case ItemActivity: return QStringLiteral("bottom-left");
        case ItemBio: return QStringLiteral("bottom-right");
        case ItemCountdown: return QStringLiteral("top-center");
        case ItemWatermark: return QStringLiteral("top-right");
        default: return QStringLiteral("bottom-right");
    }
}

int64_t OverlayLayout::currentEpochMs() {
    return QDateTime::currentMSecsSinceEpoch();
}

OverlayLayout::MidSlot OverlayLayout::computeMidSideSlotInternal(
    bool isLeft,
    int itemId,
    double overrideHeight,
    const std::array<QString, ItemCount> &zones) const
{
    const double botOff = m_snap.tickerActive ? kTickerOffset : 0.0;
    const QString topZone = isLeft ? QStringLiteral("top-left") : QStringLiteral("top-right");
    const QString midZone = isLeft ? QStringLiteral("mid-left") : QStringLiteral("mid-right");
    const QString botZone = isLeft ? QStringLiteral("bottom-left") : QStringLiteral("bottom-right");

    bool hasTop = false;
    double maxTopBottom = kEdge;
    bool hasBottom = false;
    double minBottomTop = kCanvasH - botOff - kEdge;

    struct MidEntry {
        int id;
        double h;
    };
    std::vector<MidEntry> midList;
    midList.reserve(ItemCount);

    auto considerTop = [&](double h) {
        if (h > 0.0) {
            hasTop = true;
            maxTopBottom = std::max(maxTopBottom, kEdge + h);
        }
    };
    auto considerBottom = [&](double h) {
        if (h > 0.0) {
            hasBottom = true;
            minBottomTop = std::min(minBottomTop, kCanvasH - botOff - kEdge - h);
        }
    };

    // Movable Habitat HUD & fixed top-right warning pill
    const QString hudZone = m_snap.hudCorner.isEmpty() ? QStringLiteral("top-left") : m_snap.hudCorner;
    if (m_snap.hudVisible && m_snap.hudHeight > 0.0) {
        const double hudEffH = (itemId == -2 && overrideHeight > 0.0) ? overrideHeight : m_snap.hudHeight;
        if (itemId == -2) {
            midList.push_back(MidEntry{-2, hudEffH});
        } else if (hudZone == topZone) {
            considerTop(hudEffH);
        } else if (hudZone == botZone) {
            considerBottom(hudEffH);
        } else if (hudZone == midZone) {
            midList.push_back(MidEntry{-2, hudEffH});
        }
    }
    if (!isLeft && m_snap.warningVisible && m_snap.warningHeight > 0.0) {
        considerTop(m_snap.warningHeight);
    }

    // Consistent vertical rail order: pip, news, bio, activity, countdown, watermark
    static constexpr std::array<ItemId, ItemCount> kRailOrder = {
        ItemPip, ItemNews, ItemBio, ItemActivity, ItemCountdown, ItemWatermark
    };

    for (ItemId id : kRailOrder) {
        const ItemInput &in = m_snap.items[id];
        const double effNatH = (static_cast<int>(id) == itemId && overrideHeight > 0.0)
            ? overrideHeight
            : in.naturalHeight;
        const double effActH = (in.actualHeight > 0.0) ? in.actualHeight : effNatH;

        if (static_cast<int>(id) == itemId) {
            if (effNatH > 0.0) {
                midList.push_back(MidEntry{static_cast<int>(id), effNatH});
            }
            continue;
        }
        if (!in.active) {
            continue;
        }
        const QString &z = zones[id];
        if (z == topZone || z == QStringLiteral("top-full")) {
            considerTop(effActH);
        } else if (z == botZone || z == QStringLiteral("bottom-full")) {
            considerBottom(effActH);
        } else if (z == midZone && effNatH > 0.0) {
            midList.push_back(MidEntry{static_cast<int>(id), effNatH});
        }
    }

    const double topBound = hasTop ? (maxTopBottom + kGap) : kEdge;
    const double botBound = hasBottom ? (minBottomTop - kGap) : (kCanvasH - botOff - kEdge);
    const double rawAvailSpan = botBound - topBound;
    const double availSpan = std::max(60.0, rawAvailSpan);
    const int n = static_cast<int>(midList.size());

    if (n == 0) {
        return MidSlot{static_cast<int>(std::lround(topBound)), -1, static_cast<int>(std::lround(rawAvailSpan))};
    }

    // Case 1: Sandwiched between top & bottom items -> fill the exact grid cell(s)
    // so the gap above and below is ALWAYS exactly 32px (never collapses, never overflows).
    if (hasTop && hasBottom) {
        const double totalGaps = kGap * static_cast<double>(n - 1);
        const double baseH = std::max(60.0, std::floor((availSpan - totalGaps) / static_cast<double>(n)));
        double curGridY = topBound;
        for (int g = 0; g < n; ++g) {
            const double cellH = (g == n - 1) ? std::max(60.0, botBound - curGridY) : baseH;
            if (midList[g].id == itemId) {
                return MidSlot{
                    static_cast<int>(std::lround(curGridY)),
                    static_cast<int>(std::lround(cellH)),
                    static_cast<int>(std::lround(rawAvailSpan))
                };
            }
            curGridY += cellH + kGap;
        }
        return MidSlot{
            static_cast<int>(std::lround(topBound)),
            static_cast<int>(std::lround(availSpan)),
            static_cast<int>(std::lround(rawAvailSpan))
        };
    }

    // Cases 2-4: Open on top, bottom, or both -> stack with exact 32px gap, clamping to bounds
    double midTotalH = 0.0;
    for (int i = 0; i < n; ++i) {
        midTotalH += midList[i].h;
        if (i > 0) midTotalH += kGap;
    }
    const bool clamped = midTotalH > availSpan;
    double startY = topBound;
    if (hasTop && !hasBottom) {
        startY = topBound;
    } else if (!hasTop && hasBottom) {
        startY = clamped ? topBound : (botBound - midTotalH);
    } else {
        startY = clamped ? topBound : (topBound + (availSpan - midTotalH) * 0.5);
    }

    double curY = startY;
    for (int j = 0; j < n; ++j) {
        const double itemH = clamped
            ? std::max(60.0, std::floor((availSpan - kGap * static_cast<double>(n - 1)) / static_cast<double>(n)))
            : midList[j].h;
        if (midList[j].id == itemId) {
            return MidSlot{
                static_cast<int>(std::lround(curY)),
                clamped ? static_cast<int>(std::lround(itemH)) : -1,
                static_cast<int>(std::lround(rawAvailSpan))
            };
        }
        curY += itemH + kGap;
    }

    return MidSlot{
        static_cast<int>(std::lround(startY)),
        -1,
        static_cast<int>(std::lround(rawAvailSpan))
    };
}

OverlayLayout::Rect OverlayLayout::hudRect(const std::array<QString, ItemCount> &zones) const {
    if (!m_snap.hudVisible) {
        return Rect{};
    }
    const QString zone = m_snap.hudCorner.isEmpty() ? QStringLiteral("top-left") : m_snap.hudCorner;
    const double w = std::max(kStdSideW, m_snap.hudWidth);
    const double h = std::max(140.0, m_snap.hudHeight);
    const double botOff = m_snap.tickerActive ? kTickerOffset : 0.0;
    const double rx = (zone == QStringLiteral("top-left") || zone == QStringLiteral("mid-left") || zone == QStringLiteral("bottom-left"))
        ? kEdge
        : (kCanvasW - w - kEdge);
    double ry = kEdge;
    double rh = h;
    if (isMidZone(zone)) {
        const MidSlot slot = computeMidSideSlotInternal(zone == QStringLiteral("mid-left"), -2, h, zones);
        ry = slot.y;
        if (slot.h > 0) rh = slot.h;
    } else if (isBottomRowZone(zone)) {
        ry = kCanvasH - h - kEdge - botOff;
    }
    return Rect{rx, ry, w, rh, true};
}

OverlayLayout::Rect OverlayLayout::rectForItem(
    ItemId id,
    const QString &zone,
    bool hasTopRightPip,
    const std::array<QString, ItemCount> &zones) const
{
    const double botOff = m_snap.tickerActive ? kTickerOffset : 0.0;
    const ItemInput &in = m_snap.items[id];

    if (id == ItemPip) {
        const double w = std::max(200.0, in.width > 0.0 ? in.width : kStdSideW);
        const double h = std::max(150.0, in.naturalHeight > 0.0 ? in.naturalHeight : 320.0);
        double rx = kCanvasW - w - kEdge;
        if (zone == QStringLiteral("top-left") || zone == QStringLiteral("mid-left") || zone == QStringLiteral("bottom-left")) {
            rx = kEdge;
        } else if (zone == QStringLiteral("top-center") || zone == QStringLiteral("bottom-center")) {
            rx = std::round((kCanvasW - w) * 0.5);
        }
        double ry = kEdge;
        double rh = h;
        if (isMidZone(zone)) {
            const MidSlot slot = computeMidSideSlotInternal(zone == QStringLiteral("mid-left"), ItemPip, h, zones);
            ry = slot.y;
            if (slot.h > 0) rh = slot.h;
            return Rect{rx, ry, w, rh, static_cast<double>(slot.availSpan) >= h};
        }
        if (isBottomRowZone(zone)) {
            ry = kCanvasH - h - kEdge - botOff;
        }
        return Rect{rx, ry, w, rh, true};
    }

    if (id == ItemNews) {
        const double sf = (m_snap.newsSize == QStringLiteral("small")) ? 0.80
            : ((m_snap.newsSize == QStringLiteral("large")) ? 1.22 : 1.0);
        const double stdW = (m_snap.newsSize == QStringLiteral("small")) ? 420.0
            : ((m_snap.newsSize == QStringLiteral("large")) ? 760.0 : kStdSideW);
        const double maxFull = kCanvasW - kEdge * 2.0;
        double w = maxFull;
        if (zone == QStringLiteral("bottom-full") || zone == QStringLiteral("top-full")) {
            w = maxFull;
        } else if (zone == QStringLiteral("top-center")) {
            const double rightPad = hasTopRightPip ? 605.0 : kEdge;
            const double availTop = std::max(360.0, kCanvasW - 605.0 - rightPad);
            w = std::min(stdW, availTop);
        } else {
            w = std::min(maxFull, stdW);
        }
        const double h = (in.naturalHeight > 0.0) ? std::max(90.0, in.naturalHeight) : std::round(135.0 * sf);
        double rx = std::round((kCanvasW - w) * 0.5);
        if (zone == QStringLiteral("bottom-full") || zone == QStringLiteral("top-full") ||
            zone == QStringLiteral("top-left") || zone == QStringLiteral("mid-left") ||
            zone == QStringLiteral("bottom-left")) {
            rx = kEdge;
        } else if (zone == QStringLiteral("top-right") || zone == QStringLiteral("mid-right") ||
                   zone == QStringLiteral("bottom-right")) {
            rx = kCanvasW - w - kEdge;
        } else if (zone == QStringLiteral("top-center")) {
            const double rightPad = hasTopRightPip ? 605.0 : kEdge;
            const double availTop = std::max(w, kCanvasW - 605.0 - rightPad);
            rx = std::round(605.0 + (availTop - w) * 0.5);
        }
        double ry = kCanvasH - h - kEdge - botOff;
        double rh = h;
        bool fits = true;
        if (zone == QStringLiteral("top-full") || isTopRowZone(zone)) {
            ry = kEdge;
        } else if (isMidZone(zone)) {
            const MidSlot slot = computeMidSideSlotInternal(zone == QStringLiteral("mid-left"), ItemNews, h, zones);
            ry = slot.y;
            if (slot.h > 0) rh = slot.h;
            fits = static_cast<double>(slot.availSpan) >= h;
        }
        return Rect{rx, ry, w, rh, fits};
    }

    // Widgets: activity, bio, countdown, watermark
    double minW = 200.0, defW = kStdSideW, minH = 72.0, defH = 120.0;
    if (id == ItemBio) { minW = 200.0; defW = kStdSideW; minH = 130.0; defH = 180.0; }
    else if (id == ItemCountdown) { minW = 180.0; defW = 280.0; minH = 60.0; defH = 64.0; }
    else if (id == ItemWatermark) { minW = 140.0; defW = 220.0; minH = 48.0; defH = 64.0; }

    const double baseW = (in.width > 0.0) ? std::max(minW, in.width) : defW;
    const double h = (in.naturalHeight > 0.0) ? std::max(minH, in.naturalHeight) : defH;
    const bool isMidZ = isMidZone(zone);
    const double rw = (id == ItemCountdown && isMidZ) ? kStdSideW : baseW;

    double rx = std::round((kCanvasW - rw) * 0.5);
    if (zone == QStringLiteral("top-left") || zone == QStringLiteral("mid-left") || zone == QStringLiteral("bottom-left")) {
        rx = kEdge;
    } else if (zone == QStringLiteral("top-right") || zone == QStringLiteral("mid-right") || zone == QStringLiteral("bottom-right")) {
        rx = kCanvasW - rw - kEdge;
    }
    double ry = kEdge;
    double rh = h;
    if (isMidZ) {
        const MidSlot slot = computeMidSideSlotInternal(zone == QStringLiteral("mid-left"), static_cast<int>(id), h, zones);
        ry = slot.y;
        if (slot.h > 0) rh = slot.h;
        return Rect{rx, ry, rw, rh, static_cast<double>(slot.availSpan) >= h};
    }
    if (isBottomRowZone(zone)) {
        ry = kCanvasH - h - kEdge - botOff;
    }
    return Rect{rx, ry, rw, rh, true};
}

OverlayLayout::Rect OverlayLayout::tortoiseRectPadded(double pad) const {
    const TortoiseBox &b = m_snap.tortoiseBox;
    double x1 = std::clamp(b.x1Pct, 0.0, 100.0) / 100.0 * kCanvasW;
    double y1 = std::clamp(b.y1Pct, 0.0, 100.0) / 100.0 * kCanvasH;
    double x2 = std::clamp(b.x2Pct, 0.0, 100.0) / 100.0 * kCanvasW;
    double y2 = std::clamp(b.y2Pct, 0.0, 100.0) / 100.0 * kCanvasH;
    if (x2 <= x1 + 4.0 || y2 <= y1 + 4.0) {
        const double cx = std::clamp(b.cxPct, 0.0, 100.0) / 100.0 * kCanvasW;
        const double cy = std::clamp(b.cyPct, 0.0, 100.0) / 100.0 * kCanvasH;
        x1 = cx - 90.0;
        x2 = cx + 90.0;
        y1 = cy - 70.0;
        y2 = cy + 70.0;
    }
    return Rect{x1 - pad, y1 - pad, (x2 - x1) + pad * 2.0, (y2 - y1) + pad * 2.0, true};
}

OverlayLayout::AvoidResult OverlayLayout::resolveSingleItem(
    ItemId id,
    const QString &curZone,
    int64_t returnClearSinceMs,
    const QString &prefZone,
    bool isActive,
    bool hasTopRightPip,
    const std::array<QString, ItemCount> &zones,
    const QList<Rect> &obstacles,
    const Rect &tRect,
    const Rect &tHyst,
    bool hasBox,
    bool immediate,
    int64_t nowMs,
    int64_t dwellMs) const
{
    if (!m_snap.avoidTortoise || !isActive) {
        return AvoidResult{prefZone, 0};
    }

    const QString effectiveCur = curZone.isEmpty() ? prefZone : curZone;

    if (!hasBox) {
        if (immediate || effectiveCur == prefZone) {
            return AvoidResult{prefZone, 0};
        }
        if (returnClearSinceMs <= 0) {
            return AvoidResult{effectiveCur, nowMs};
        }
        if (nowMs - returnClearSinceMs >= dwellMs) {
            return AvoidResult{prefZone, 0};
        }
        return AvoidResult{effectiveCur, returnClearSinceMs};
    }

    static const QStringList kCorners = {
        QStringLiteral("bottom-right"),
        QStringLiteral("bottom-left"),
        QStringLiteral("top-right"),
        QStringLiteral("top-left")
    };
    static const QStringList kMidCandidates = {
        QStringLiteral("bottom-right"),
        QStringLiteral("bottom-left"),
        QStringLiteral("top-right"),
        QStringLiteral("top-left"),
        QStringLiteral("mid-right"),
        QStringLiteral("mid-left")
    };

    // Corner items ONLY move to unoccupied corners; mid-side items may also use the opposite mid-side slot.
    const QStringList &candidates = isMidZone(prefZone) ? kMidCandidates : kCorners;
    const Rect prefR = rectForItem(id, prefZone, hasTopRightPip, zones);
    const Rect curR = rectForItem(id, effectiveCur, hasTopRightPip, zones);

    if (rectOverlapArea(prefR, tHyst) == 0.0) {
        if (immediate || effectiveCur == prefZone) {
            return AvoidResult{prefZone, 0};
        }
        if (returnClearSinceMs <= 0) {
            return AvoidResult{effectiveCur, nowMs};
        }
        if (nowMs - returnClearSinceMs >= dwellMs) {
            return AvoidResult{prefZone, 0};
        }
        return AvoidResult{effectiveCur, returnClearSinceMs};
    }

    auto obstacleOverlap = [&](const Rect &r) {
        double sum = 0.0;
        for (const Rect &obs : obstacles) {
            if (obs.w > 0.0 && obs.h > 0.0) {
                sum += rectOverlapArea(r, obs);
            }
        }
        return sum;
    };

    const bool curAllowed = candidates.contains(effectiveCur);
    const bool curBlocked = (effectiveCur != prefZone && (!curAllowed || !curR.fits))
        || rectOverlapArea(curR, tRect) > 0.0
        || (effectiveCur != prefZone && obstacleOverlap(curR) > 0.0);

    if (!curBlocked && !immediate) {
        return AvoidResult{effectiveCur, 0};
    }
    if (effectiveCur == prefZone && rectOverlapArea(prefR, tRect) == 0.0) {
        return AvoidResult{prefZone, 0};
    }

    QString bestFreeZ;
    Rect bestFreeR;
    double bestFreeScore = 1e18;

    for (const QString &z : candidates) {
        const Rect r = rectForItem(id, z, hasTopRightPip, zones);
        if (!r.fits) {
            continue;
        }
        if (obstacleOverlap(r) > 0.0) {
            continue;
        }
        const double isMidPenalty = isMidZone(z) ? 5000.0 : 0.0;
        const double score = rectOverlapArea(r, tRect) * 100.0
            + isMidPenalty
            + rectCenterDist(r, prefR) * 0.05
            + (z == prefZone ? -15.0 : 0.0);
        if (score < bestFreeScore) {
            bestFreeScore = score;
            bestFreeZ = z;
            bestFreeR = r;
        }
    }

    if (!bestFreeZ.isEmpty()) {
        const double prefTortOverlap = rectOverlapArea(prefR, tRect);
        const double bestTortOverlap = rectOverlapArea(bestFreeR, tRect);
        if (bestTortOverlap < prefTortOverlap || obstacleOverlap(prefR) > 0.0) {
            return AvoidResult{bestFreeZ, 0};
        }
    }
    return AvoidResult{prefZone, 0};
}

void OverlayLayout::resolveInternal(bool forceImmediate, int64_t nowMs) {
    if (nowMs < 0) {
        nowMs = currentEpochMs();
    }

    const bool globalImmediate = forceImmediate
        || !m_hasSnapshot
        || (m_snap.cameraKey != m_prevCameraKey)
        || (m_snap.avoidTortoise != m_prevAvoidTortoise);

    std::array<bool, ItemCount> itemImmediate{};
    for (int i = 0; i < ItemCount; ++i) {
        const ItemId id = static_cast<ItemId>(i);
        if (m_snap.items[i].preferredZone.isEmpty()) {
            m_snap.items[i].preferredZone = defaultZoneFor(id);
        }
        itemImmediate[i] = globalImmediate
            || (m_snap.items[i].preferredZone != m_prevPreferred[i])
            || (m_snap.items[i].active != m_prevActive[i]);
    }

    const QString oldHudCorner = m_resolvedHudCorner;
    const MidSlot oldHudMidSlot = m_hudMidSlot;
    const std::array<QString, ItemCount> oldResolved = m_resolved;
    const std::array<MidSlot, ItemCount> oldMidSlots = m_midSlots;
    const bool oldNeedsDwell = m_needsDwellTick;

    const QString hudZone = m_snap.hudCorner.isEmpty() ? QStringLiteral("top-left") : m_snap.hudCorner;
    m_resolvedHudCorner = hudZone;

    // Working zone table updated progressively as each item resolves
    std::array<QString, ItemCount> workingZones = m_resolved;
    for (int i = 0; i < ItemCount; ++i) {
        if (workingZones[i].isEmpty()) {
            workingZones[i] = m_snap.items[i].preferredZone;
        }
    }

    const bool hasBox = m_snap.tortoiseBox.valid;
    const Rect tRect = hasBox ? tortoiseRectPadded(24.0) : Rect{};
    const Rect tHyst = hasBox ? tortoiseRectPadded(64.0) : Rect{};

    const Rect hudObs = m_snap.hudVisible ? paddedObstacle(hudRect(workingZones)) : Rect{};

    // Initial obstacle hints from current/preferred positions
    std::array<Rect, ItemCount> obs{};
    const bool initialTopRightPip = m_snap.items[ItemPip].active && workingZones[ItemPip] == QStringLiteral("top-right");
    for (int i = 0; i < ItemCount; ++i) {
        const ItemId id = static_cast<ItemId>(i);
        if (m_snap.items[i].active) {
            obs[i] = paddedObstacle(rectForItem(id, workingZones[i], initialTopRightPip, workingZones));
        }
    }

    // Resolve sequentially in priority order: PiP -> News -> Activity -> Bio -> Countdown -> Watermark
    for (int i = 0; i < ItemCount; ++i) {
        const ItemId id = static_cast<ItemId>(i);
        const bool effTopRightPip = m_snap.items[ItemPip].active && workingZones[ItemPip] == QStringLiteral("top-right");

        QList<Rect> others;
        others.reserve(ItemCount);
        if (hudObs.w > 0.0 && hudObs.h > 0.0) {
            others.append(hudObs);
        }
        for (int j = 0; j < ItemCount; ++j) {
            if (j == i) continue;
            if (obs[j].w > 0.0 && obs[j].h > 0.0) {
                others.append(obs[j]);
            }
        }

        const AvoidResult res = resolveSingleItem(
            id,
            workingZones[i],
            m_returnClearSinceMs[i],
            m_snap.items[i].preferredZone,
            m_snap.items[i].active,
            effTopRightPip,
            workingZones,
            others,
            tRect,
            tHyst,
            hasBox,
            itemImmediate[i],
            nowMs,
            kDwellMs
        );
        workingZones[i] = res.zone;
        m_resolved[i] = res.zone;
        m_returnClearSinceMs[i] = res.returnClearSinceMs;

        // Update this item's obstacle rect immediately so subsequent items respect its new slot
        const bool postTopRightPip = m_snap.items[ItemPip].active && workingZones[ItemPip] == QStringLiteral("top-right");
        if (m_snap.items[i].active) {
            obs[i] = paddedObstacle(rectForItem(id, workingZones[i], postTopRightPip, workingZones));
        } else {
            obs[i] = Rect{};
        }
    }

    // Recompute mid-side slots using the final resolved zones
    if (m_snap.hudVisible && isMidZone(m_resolvedHudCorner)) {
        m_hudMidSlot = computeMidSideSlotInternal(m_resolvedHudCorner == QStringLiteral("mid-left"), -2, -1.0, m_resolved);
    } else {
        m_hudMidSlot = MidSlot{-1, -1, 0};
    }
    for (int i = 0; i < ItemCount; ++i) {
        const QString &z = m_resolved[i];
        if (isMidZone(z)) {
            m_midSlots[i] = computeMidSideSlotInternal(z == QStringLiteral("mid-left"), i, -1.0, m_resolved);
        } else {
            m_midSlots[i] = MidSlot{-1, -1, 0};
        }
    }

    bool needsDwell = false;
    for (int i = 0; i < ItemCount; ++i) {
        if (m_resolved[i] != m_snap.items[i].preferredZone) {
            needsDwell = true;
            break;
        }
    }
    m_needsDwellTick = needsDwell;

    m_hasSnapshot = true;
    m_prevCameraKey = m_snap.cameraKey;
    m_prevAvoidTortoise = m_snap.avoidTortoise;
    for (int i = 0; i < ItemCount; ++i) {
        m_prevPreferred[i] = m_snap.items[i].preferredZone;
        m_prevActive[i] = m_snap.items[i].active;
    }

    if (m_resolvedHudCorner != oldHudCorner || m_hudMidSlot != oldHudMidSlot ||
        m_resolved != oldResolved || m_midSlots != oldMidSlots || m_needsDwellTick != oldNeedsDwell) {
        ++m_revision;
        m_inResolve = true;
        Q_EMIT layoutChanged();
        m_inResolve = false;
    }
}

void OverlayLayout::updateSnapshot(const LayoutSnapshot &snapshot, bool immediate, int64_t nowMs) {
    if (m_inResolve) {
        // Coalesce re-entrant calls triggered synchronously by QML layoutChanged() bindings
        // onto the next event loop turn so an infinite binding loop is impossible.
        m_pendingSnapshot = snapshot;
        m_hasPendingSnapshot = true;
        m_pendingImmediate = m_pendingImmediate || immediate;
        if (!m_flushScheduled) {
            m_flushScheduled = true;
            QTimer::singleShot(0, this, [this]() {
                m_flushScheduled = false;
                if (!m_hasPendingSnapshot) {
                    return;
                }
                const LayoutSnapshot next = m_pendingSnapshot;
                const bool imm = m_pendingImmediate;
                m_hasPendingSnapshot = false;
                m_pendingImmediate = false;
                updateSnapshot(next, imm, -1);
            });
        }
        return;
    }
    m_snap = snapshot;
    resolveInternal(immediate, nowMs);
}

void OverlayLayout::updateFromQml(const QVariantMap &m, bool immediate) {
    LayoutSnapshot snap;
    snap.cameraKey = m.value(QStringLiteral("cameraKey")).toString();
    snap.avoidTortoise = m.value(QStringLiteral("avoidTortoise")).toBool();
    snap.tickerActive = m.value(QStringLiteral("tickerActive")).toBool();
    snap.hudVisible = m.value(QStringLiteral("hudVisible"), true).toBool();
    const QString hc = m.value(QStringLiteral("hudCorner"), QStringLiteral("top-left")).toString().trimmed().toLower();
    snap.hudCorner = hc.isEmpty() ? QStringLiteral("top-left") : hc;
    snap.hudWidth = m.value(QStringLiteral("hudWidth"), kStdSideW).toDouble();
    snap.hudHeight = m.value(QStringLiteral("hudHeight"), 240.0).toDouble();
    snap.warningVisible = m.value(QStringLiteral("warningVisible"), false).toBool();
    snap.warningHeight = m.value(QStringLiteral("warningHeight"), 0.0).toDouble();
    snap.newsSize = m.value(QStringLiteral("newsSize"), QStringLiteral("normal")).toString();

    const QVariantMap tb = m.value(QStringLiteral("tortoiseBox")).toMap();
    snap.tortoiseBox.valid = tb.value(QStringLiteral("valid"), false).toBool();
    snap.tortoiseBox.x1Pct = tb.value(QStringLiteral("x1Pct"), 0.0).toDouble();
    snap.tortoiseBox.y1Pct = tb.value(QStringLiteral("y1Pct"), 0.0).toDouble();
    snap.tortoiseBox.x2Pct = tb.value(QStringLiteral("x2Pct"), 0.0).toDouble();
    snap.tortoiseBox.y2Pct = tb.value(QStringLiteral("y2Pct"), 0.0).toDouble();
    snap.tortoiseBox.cxPct = tb.value(QStringLiteral("cxPct"), 50.0).toDouble();
    snap.tortoiseBox.cyPct = tb.value(QStringLiteral("cyPct"), 50.0).toDouble();

    const QVariantMap itemsMap = m.value(QStringLiteral("items")).toMap();
    for (int i = 0; i < ItemCount; ++i) {
        const ItemId id = static_cast<ItemId>(i);
        const QVariantMap im = itemsMap.value(QLatin1String(keyFromItemId(id))).toMap();
        ItemInput &in = snap.items[i];
        in.active = im.value(QStringLiteral("active"), false).toBool();
        const QString pref = im.value(QStringLiteral("preferred")).toString();
        in.preferredZone = pref.isEmpty() ? defaultZoneFor(id) : pref;
        in.width = im.value(QStringLiteral("width"), kStdSideW).toDouble();
        in.naturalHeight = im.value(QStringLiteral("naturalHeight"), 120.0).toDouble();
        in.actualHeight = im.value(QStringLiteral("actualHeight"), in.naturalHeight).toDouble();
    }

    updateSnapshot(snap, immediate, -1);
}

void OverlayLayout::tickDwell() {
    if (!m_hasSnapshot) {
        return;
    }
    resolveInternal(false, -1);
}

QVariantMap OverlayLayout::computeMidSideSlot(const QString &side,
                                              const QString &itemKey,
                                              double overrideHeight) const
{
    const int id = itemIdFromKey(itemKey);
    const MidSlot slot = computeMidSideSlotInternal(side == QStringLiteral("left"), id, overrideHeight, m_resolved);
    return slot.toVariantMap();
}
