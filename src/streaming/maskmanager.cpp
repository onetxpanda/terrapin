#include "maskmanager.hpp"

#include <algorithm>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantMap>

static const char *MasksConfigKey = "masks/config";

MaskManager::MaskManager(QQuickItem *parent)
    : QQuickItem{parent}
{
    load();
}

MaskRect MaskManager::clampRect(double x, double y, double w, double h) {
    constexpr double minSize = 0.04;
    w = std::clamp(w, minSize, 1.0);
    h = std::clamp(h, minSize, 1.0);
    x = std::clamp(x, 0.0, 1.0 - w);
    y = std::clamp(y, 0.0, 1.0 - h);
    return MaskRect{x, y, w, h};
}

CameraMaskConfig MaskManager::defaultConfigFor(const QString &cameraKey) {
    CameraMaskConfig cfg;
    if (cameraKey.contains(QStringLiteral("yard"), Qt::CaseInsensitive)) {
        cfg.enabled = true;
        cfg.inverted = true;
        cfg.zones.append(MaskRect{200.0 / 1920.0, (270.0 - 12.0) / 1080.0, (1920.0 - 350.0 - 200.0) / 1920.0, 1.0 - ((270.0 - 12.0) / 1080.0)});
    } else {
        cfg.enabled = false;
        cfg.inverted = false;
        cfg.zones.append(MaskRect{0.2, 0.2, 0.6, 0.6});
    }
    return cfg;
}

CameraMaskConfig MaskManager::resolvedConfig(const QString &cameraKey) const {
    auto it = m_configs.constFind(cameraKey);
    if (it != m_configs.constEnd()) {
        return it.value();
    }
    return defaultConfigFor(cameraKey);
}

void MaskManager::load() {
    m_configs.clear();
    QByteArray raw = m_settings.value(MasksConfigKey).toByteArray();
    if (raw.isEmpty()) {
        return;
    }

    QJsonDocument doc = QJsonDocument::fromJson(raw);
    if (!doc.isObject()) {
        return;
    }

    const QJsonObject root = doc.object();
    for (auto it = root.constBegin(); it != root.constEnd(); ++it) {
        if (!it.value().isObject()) {
            continue;
        }
        QJsonObject obj = it.value().toObject();
        CameraMaskConfig cfg;
        cfg.enabled = obj.value(QStringLiteral("enabled")).toBool(false);
        cfg.inverted = obj.value(QStringLiteral("inverted")).toBool(false);
        const QJsonArray arr = obj.value(QStringLiteral("zones")).toArray();
        for (const QJsonValue &zv : arr) {
            if (!zv.isObject()) {
                continue;
            }
            QJsonObject zo = zv.toObject();
            cfg.zones.append(clampRect(
                zo.value(QStringLiteral("x")).toDouble(0.2),
                zo.value(QStringLiteral("y")).toDouble(0.2),
                zo.value(QStringLiteral("w")).toDouble(0.6),
                zo.value(QStringLiteral("h")).toDouble(0.6)
            ));
        }
        m_configs.insert(it.key(), cfg);
    }
}

void MaskManager::save() {
    QJsonObject root;
    for (auto it = m_configs.constBegin(); it != m_configs.constEnd(); ++it) {
        QJsonObject obj;
        obj.insert(QStringLiteral("enabled"), it->enabled);
        obj.insert(QStringLiteral("inverted"), it->inverted);
        QJsonArray arr;
        for (const MaskRect &r : it->zones) {
            QJsonObject zo;
            zo.insert(QStringLiteral("x"), r.x);
            zo.insert(QStringLiteral("y"), r.y);
            zo.insert(QStringLiteral("w"), r.w);
            zo.insert(QStringLiteral("h"), r.h);
            arr.append(zo);
        }
        obj.insert(QStringLiteral("zones"), arr);
        root.insert(it.key(), obj);
    }

    m_settings.setValue(MasksConfigKey, QJsonDocument(root).toJson(QJsonDocument::Compact));
    m_settings.sync();
    ++m_revision;
    Q_EMIT masksChanged();
}

bool MaskManager::isEnabled(const QString &cameraKey) const {
    if (cameraKey.isEmpty()) {
        return false;
    }
    return resolvedConfig(cameraKey).enabled;
}

void MaskManager::setEnabled(const QString &cameraKey, bool enabled) {
    if (cameraKey.isEmpty()) {
        return;
    }
    CameraMaskConfig cfg = resolvedConfig(cameraKey);
    if (cfg.enabled == enabled && m_configs.contains(cameraKey)) {
        return;
    }
    cfg.enabled = enabled;
    if (cfg.enabled && cfg.zones.isEmpty()) {
        cfg.zones.append(MaskRect{0.2, 0.2, 0.6, 0.6});
    }
    m_configs.insert(cameraKey, cfg);
    save();
}

bool MaskManager::isInverted(const QString &cameraKey) const {
    if (cameraKey.isEmpty()) {
        return false;
    }
    return resolvedConfig(cameraKey).inverted;
}

void MaskManager::setInverted(const QString &cameraKey, bool inverted) {
    if (cameraKey.isEmpty()) {
        return;
    }
    CameraMaskConfig cfg = resolvedConfig(cameraKey);
    if (cfg.inverted == inverted && m_configs.contains(cameraKey)) {
        return;
    }
    cfg.inverted = inverted;
    if (cfg.zones.isEmpty()) {
        cfg.zones.append(MaskRect{0.2, 0.2, 0.6, 0.6});
    }
    m_configs.insert(cameraKey, cfg);
    save();
}

QVariantList MaskManager::zones(const QString &cameraKey) const {
    QVariantList list;
    if (cameraKey.isEmpty()) {
        return list;
    }
    const CameraMaskConfig cfg = resolvedConfig(cameraKey);
    for (const MaskRect &r : cfg.zones) {
        QVariantMap m;
        m.insert(QStringLiteral("x"), r.x);
        m.insert(QStringLiteral("y"), r.y);
        m.insert(QStringLiteral("w"), r.w);
        m.insert(QStringLiteral("h"), r.h);
        list.append(m);
    }
    return list;
}

void MaskManager::setZones(const QString &cameraKey, const QVariantList &zones) {
    if (cameraKey.isEmpty()) {
        return;
    }
    CameraMaskConfig cfg = resolvedConfig(cameraKey);
    cfg.zones.clear();
    for (const QVariant &zv : zones) {
        QVariantMap m = zv.toMap();
        cfg.zones.append(clampRect(
            m.value(QStringLiteral("x"), 0.2).toDouble(),
            m.value(QStringLiteral("y"), 0.2).toDouble(),
            m.value(QStringLiteral("w"), 0.5).toDouble(),
            m.value(QStringLiteral("h"), 0.5).toDouble()
        ));
    }
    m_configs.insert(cameraKey, cfg);
    save();
}

QString MaskManager::summary(const QString &cameraKey) const {
    if (cameraKey.isEmpty()) {
        return QStringLiteral("Off");
    }
    const CameraMaskConfig cfg = resolvedConfig(cameraKey);
    if (!cfg.enabled) {
        return QStringLiteral("Off");
    }
    if (cfg.inverted) {
        return QStringLiteral("Mask Outside (Cutout)");
    }
    int n = cfg.zones.size();
    return n == 1
        ? QStringLiteral("Mask Inside \u00B7 1 zone")
        : QStringLiteral("Mask Inside \u00B7 %1 zones").arg(n);
}

void MaskManager::resetCamera(const QString &cameraKey) {
    if (cameraKey.isEmpty()) {
        return;
    }
    m_configs.insert(cameraKey, defaultConfigFor(cameraKey));
    save();
}
