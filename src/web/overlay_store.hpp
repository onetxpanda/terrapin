#ifndef OVERLAY_STORE_HPP
#define OVERLAY_STORE_HPP

#include <cstdint>

#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QVariantMap>

#include "overlay_layout.hpp"

class OverlayStore
{
public:
    struct BreakingNewsItem {
        QString headline;
        QString kicker;
        QString subline;
        QString style;
        QString icon;
    };

    OverlayStore();

    static QString storageFilePath();
    static QJsonObject defaultChannelOverlaysJson();
    static QJsonObject mergeSanitizeChannelOverlays(const QJsonObject &base, const QJsonObject &patch);

    static QString sanitizeBnStyle(const QString &s);
    static QString sanitizeBnIcon(const QString &s);
    static QString sanitizeBnPosition(const QString &p);
    static QString sanitizeBnSize(const QString &s);
    static QString sanitizeHudCorner(const QString &c);

    // Loads from overlays.json; migrates one-time from QSettings if file does not exist yet.
    void load(QObject *appSettings = nullptr);
    bool save() const;

    bool checkBreakingNewsExpiry();

    bool isBreakingNewsEnabled() const { return m_bnEnabled; }
    QString breakingNewsZoneForCamera(const QString &cameraKey) const;

    QJsonObject breakingNewsJson() const;
    QVariantMap breakingNewsQmlMap() const;
    QJsonObject channelOverlaysJson() const { return m_channelOverlays; }
    QVariantMap channelOverlaysQmlMap() const { return m_channelOverlays.toVariantMap(); }

    QList<OverlayLayout::ZoneOccupancy> zoneOccupancies(
        bool hudOn,
        const QString &hudCorner,
        bool pipOn,
        const QString &pipCorner,
        const QString &cameraKey,
        const QJsonObject *candidateWidgets = nullptr) const;

    QString checkPipConflict(const QString &desiredCorner,
                             const QString &cameraKey,
                             bool hudOn,
                             const QString &hudCorner) const;

    QString checkHudConflict(const QString &desiredCorner,
                             const QString &cameraKey,
                             bool pipOn,
                             const QString &pipCorner) const;

    // Returns true on success (dirtyOut indicates whether QML should be updated).
    bool updateBreakingNews(const QJsonObject &patch,
                            const QString &activeCamKey,
                            bool hudOn,
                            const QString &hudCorner,
                            bool pipOn,
                            const QString &pipCorner,
                            bool &dirtyOut,
                            QString &errorOut,
                            int &httpStatusOut);

    // Returns true on success.
    bool updateChannelOverlays(const QJsonObject &patch,
                               const QString &activeCamKey,
                               bool hudOn,
                               const QString &hudCorner,
                               bool pipOn,
                               const QString &pipCorner,
                               QString &errorOut,
                               int &httpStatusOut);

private:
    bool loadFromJsonFile(const QString &path);
    void loadLegacyFromQSettings(QObject *appSettings);
    void seedDefaultHistoryIfEmpty();
    void loadBreakingNewsFromJson(const QJsonObject &obj);
    QJsonObject serializeBreakingNewsForStorage() const;

    bool m_bnEnabled = false;
    QString m_bnStyle = QStringLiteral("breaking");
    QString m_bnIcon = QStringLiteral("hibiscus");
    QString m_bnSize = QStringLiteral("normal");
    QString m_bnKicker = QStringLiteral("BREAKING NEWS");
    QString m_bnHeadline;
    QString m_bnSubline;
    QString m_bnDefaultPosition = QStringLiteral("bottom-full");
    QVariantMap m_bnCameraPositions;
    QList<BreakingNewsItem> m_bnHistory;
    int m_bnDurationMinutes = 0;
    int64_t m_bnExpiresAtEpochMs = 0;
    bool m_bnHistoryInitialized = false;

    QJsonObject m_channelOverlays;
};

#endif // OVERLAY_STORE_HPP
