#ifndef OVERLAY_LAYOUT_HPP
#define OVERLAY_LAYOUT_HPP

#include <array>
#include <cstdint>

#include <QList>
#include <QObject>
#include <QString>
#include <QVariantMap>

class OverlayLayout : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString resolvedHudCorner READ resolvedHudCorner NOTIFY layoutChanged)
    Q_PROPERTY(QString resolvedPipCorner READ resolvedPipCorner NOTIFY layoutChanged)
    Q_PROPERTY(QString resolvedNewsPlacement READ resolvedNewsPlacement NOTIFY layoutChanged)
    Q_PROPERTY(QString resolvedActivityCorner READ resolvedActivityCorner NOTIFY layoutChanged)
    Q_PROPERTY(QString resolvedBioCorner READ resolvedBioCorner NOTIFY layoutChanged)
    Q_PROPERTY(QString resolvedCountdownPosition READ resolvedCountdownPosition NOTIFY layoutChanged)
    Q_PROPERTY(QString resolvedWatermarkCorner READ resolvedWatermarkCorner NOTIFY layoutChanged)

    Q_PROPERTY(QVariantMap hudMidSlot READ hudMidSlot NOTIFY layoutChanged)
    Q_PROPERTY(QVariantMap pipMidSlot READ pipMidSlot NOTIFY layoutChanged)
    Q_PROPERTY(QVariantMap newsMidSlot READ newsMidSlot NOTIFY layoutChanged)
    Q_PROPERTY(QVariantMap activityMidSlot READ activityMidSlot NOTIFY layoutChanged)
    Q_PROPERTY(QVariantMap bioMidSlot READ bioMidSlot NOTIFY layoutChanged)
    Q_PROPERTY(QVariantMap countdownMidSlot READ countdownMidSlot NOTIFY layoutChanged)
    Q_PROPERTY(QVariantMap watermarkMidSlot READ watermarkMidSlot NOTIFY layoutChanged)

    Q_PROPERTY(bool needsDwellTick READ needsDwellTick NOTIFY layoutChanged)
    Q_PROPERTY(int revision READ revision NOTIFY layoutChanged)

public:
    enum ItemId {
        ItemPip = 0,
        ItemNews,
        ItemActivity,
        ItemBio,
        ItemCountdown,
        ItemWatermark,
        ItemCount
    };

    struct Rect {
        double x = 0.0;
        double y = 0.0;
        double w = 0.0;
        double h = 0.0;
        bool fits = true;
    };

    struct MidSlot {
        int y = -1;
        int h = -1;
        int availSpan = 0;

        bool operator==(const MidSlot &o) const {
            return y == o.y && h == o.h && availSpan == o.availSpan;
        }
        bool operator!=(const MidSlot &o) const { return !(*this == o); }
        QVariantMap toVariantMap() const;
    };

    struct ItemInput {
        bool active = false;
        QString preferredZone;
        double width = 545.0;
        double naturalHeight = 120.0;
        double actualHeight = 0.0;
    };

    struct TortoiseBox {
        bool valid = false;
        double x1Pct = 0.0;
        double y1Pct = 0.0;
        double x2Pct = 0.0;
        double y2Pct = 0.0;
        double cxPct = 50.0;
        double cyPct = 50.0;
    };

    struct LayoutSnapshot {
        QString cameraKey;
        bool avoidTortoise = false;
        bool tickerActive = false;
        bool hudVisible = true;
        QString hudCorner = QStringLiteral("top-left");
        double hudWidth = 545.0;
        double hudHeight = 240.0;
        bool warningVisible = false;
        double warningHeight = 0.0;
        QString newsSize = QStringLiteral("normal");
        TortoiseBox tortoiseBox;
        std::array<ItemInput, ItemCount> items;
    };

    struct ZoneOccupancy {
        QString key;
        QString label;
        QString zone;
        bool active = false;
    };

    explicit OverlayLayout(QObject *parent = nullptr);

    // Shared zone mutual-exclusion primitives (single source of truth for REST + layout)
    static bool zonesConflict(const QString &a, const QString &b);
    static QString prettyZoneLabel(const QString &zone);
    static QString findZoneConflict(const QString &excludeKey,
                                    const QString &desiredZone,
                                    const QList<ZoneOccupancy> &items);

    static double rectOverlapArea(const Rect &a, const Rect &b);
    static double rectCenterDist(const Rect &a, const Rect &b);
    static Rect paddedObstacle(const Rect &r, double pad = 16.0);

    // Core resolution API (callable from C++ tests with deterministic nowMs or from QML)
    void updateSnapshot(const LayoutSnapshot &snapshot, bool immediate = false, int64_t nowMs = -1);
    Q_INVOKABLE void updateFromQml(const QVariantMap &snapshotMap, bool immediate = false);
    Q_INVOKABLE void tickDwell();
    Q_INVOKABLE QVariantMap computeMidSideSlot(const QString &side,
                                               const QString &itemKey,
                                               double overrideHeight = -1.0) const;

    QString resolvedHudCorner() const { return m_resolvedHudCorner; }
    QString resolvedPipCorner() const { return m_resolved[ItemPip]; }
    QString resolvedNewsPlacement() const { return m_resolved[ItemNews]; }
    QString resolvedActivityCorner() const { return m_resolved[ItemActivity]; }
    QString resolvedBioCorner() const { return m_resolved[ItemBio]; }
    QString resolvedCountdownPosition() const { return m_resolved[ItemCountdown]; }
    QString resolvedWatermarkCorner() const { return m_resolved[ItemWatermark]; }

    QVariantMap hudMidSlot() const { return m_hudMidSlot.toVariantMap(); }
    QVariantMap pipMidSlot() const { return m_midSlots[ItemPip].toVariantMap(); }
    QVariantMap newsMidSlot() const { return m_midSlots[ItemNews].toVariantMap(); }
    QVariantMap activityMidSlot() const { return m_midSlots[ItemActivity].toVariantMap(); }
    QVariantMap bioMidSlot() const { return m_midSlots[ItemBio].toVariantMap(); }
    QVariantMap countdownMidSlot() const { return m_midSlots[ItemCountdown].toVariantMap(); }
    QVariantMap watermarkMidSlot() const { return m_midSlots[ItemWatermark].toVariantMap(); }

    MidSlot hudMidSlotStruct() const { return m_hudMidSlot; }
    MidSlot midSlotFor(ItemId id) const { return m_midSlots[id]; }
    QString resolvedZoneFor(ItemId id) const { return m_resolved[id]; }

    bool needsDwellTick() const { return m_needsDwellTick; }
    int revision() const { return m_revision; }

Q_SIGNALS:
    void layoutChanged();

private:
    static int itemIdFromKey(const QString &key);
    static const char *keyFromItemId(ItemId id);
    static QString defaultZoneFor(ItemId id);

    MidSlot computeMidSideSlotInternal(bool isLeft,
                                       int itemId,
                                       double overrideHeight,
                                       const std::array<QString, ItemCount> &zones) const;
    Rect hudRect(const std::array<QString, ItemCount> &zones) const;
    Rect rectForItem(ItemId id,
                     const QString &zone,
                     bool hasTopRightPip,
                     const std::array<QString, ItemCount> &zones) const;
    Rect tortoiseRectPadded(double pad) const;

    struct AvoidResult {
        QString zone;
        int64_t returnClearSinceMs = 0;
    };

    AvoidResult resolveSingleItem(ItemId id,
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
                                  int64_t dwellMs) const;

    void resolveInternal(bool forceImmediate, int64_t nowMs);
    static int64_t currentEpochMs();

    LayoutSnapshot m_snap;
    bool m_hasSnapshot = false;
    QString m_prevCameraKey;
    bool m_prevAvoidTortoise = false;
    std::array<QString, ItemCount> m_prevPreferred;
    std::array<bool, ItemCount> m_prevActive{};

    QString m_resolvedHudCorner = QStringLiteral("top-left");
    MidSlot m_hudMidSlot;
    std::array<QString, ItemCount> m_resolved;
    std::array<int64_t, ItemCount> m_returnClearSinceMs{};
    std::array<MidSlot, ItemCount> m_midSlots;
    bool m_needsDwellTick = false;
    int m_revision = 0;

    // Re-entrancy guard: prevents QML bindings triggered by layoutChanged() from
    // synchronously re-entering resolveInternal() in an infinite binding loop.
    bool m_inResolve = false;
    bool m_hasPendingSnapshot = false;
    bool m_pendingImmediate = false;
    bool m_flushScheduled = false;
    LayoutSnapshot m_pendingSnapshot;
};

#endif // OVERLAY_LAYOUT_HPP
