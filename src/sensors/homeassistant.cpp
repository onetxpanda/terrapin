#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

#include <QtEndian>
#include <QDebug>
#include <QDateTime>
#include <QString>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QQuickWindow>
#include <QUrlQuery>
#include <QNetworkDatagram>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QAuthenticator>

#include "homeassistant.hpp"

Q_DECLARE_LOGGING_CATEGORY(homeassistant)
Q_LOGGING_CATEGORY(homeassistant, "homeassistant")

HomeAssistant::HomeAssistant(QObject *parent): QObject{parent}, m_settings{this} {}

HomeAssistant::~HomeAssistant() {}

void HomeAssistant::watchdog() {}

bool HomeAssistant::usingSupervisor() const {
    return !qEnvironmentVariable("SUPERVISOR_TOKEN").trimmed().isEmpty();
}

QUrl HomeAssistant::getUrl() {
    if (usingSupervisor()) {
        return QUrl(QStringLiteral("ws://supervisor/core/websocket"));
    }
    m_settings.sync();

    QUrl url;

    url = m_settings.value(HAURLKey).toString();
    if (url.isEmpty()) {
        url = m_internal_url;
    }

    return url;
}

bool HomeAssistant::haEnabled() {
    if (usingSupervisor()) {
        return true;
    }
    m_settings.sync();

    return m_settings.value(HAEnabledKey, false).toBool();
}

bool HomeAssistant::mdnsEnabled() {
    if (usingSupervisor()) {
        return false;
    }
    m_settings.sync();

    return m_settings.value(HAMDNSKey, true).toBool();
}

QString HomeAssistant::getToken() {
    if (usingSupervisor()) {
        return qEnvironmentVariable("SUPERVISOR_TOKEN").trimmed();
    }
    m_settings.sync();

    return m_settings.value(HATokenKey).toString();
}

QString HomeAssistant::cameraSelectEntity() {
    QString env = qEnvironmentVariable("TERRAPIN_HA_ENTITY_ID").trimmed();
    if (!env.isEmpty()) {
        return env;
    }
    m_settings.sync();
    return m_settings.value(QStringLiteral("homeassistant/cameraSelectEntity")).toString().trimmed();
}

void HomeAssistant::setup() {
    rebuildWatchedEntities();
    m_websocket = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);

    QObject::connect(m_websocket, &QWebSocket::connected, this, &HomeAssistant::onWSConnected);
    QObject::connect(m_websocket, &QWebSocket::disconnected, this, &HomeAssistant::onWSClosed);
    QObject::connect(m_websocket, &QWebSocket::textMessageReceived, this, &HomeAssistant::onWSTextMessageReceived);
    QObject::connect(this, &HomeAssistant::shouldReconnect, this, &HomeAssistant::onShouldReconnect);

    if (haEnabled()) {
        if (!mdnsEnabled()) {
            //qDebug(homeassistant) << "MDNS disabled, using manual Home Assistant connection";
            reconnect();
        }
    }

    m_watchdog = new QTimer(this);
    m_watchdog->setSingleShot(false);
    m_watchdog->start(1000);
    QObject::connect(m_watchdog, &QTimer::timeout, this, &HomeAssistant::watchdog);

    m_forecast_timer = new QTimer(this);
    m_forecast_timer->setSingleShot(false);
    m_forecast_timer->start(15 * 60 * 1000); // refresh hourly forecast every 15 minutes
    QObject::connect(m_forecast_timer, &QTimer::timeout, this, &HomeAssistant::requestWeatherForecast);
}

void HomeAssistant::onShouldReconnect() {
    m_ha_connection_state = HAConnectionState::Disconnected;
    if (m_websocket->state() == QAbstractSocket::UnconnectedState) {
        reconnect();
    } else {
        m_websocket->close();
    }
}

void HomeAssistant::reconnect() {
    if (!haEnabled()) {
        return;
    }

    //qDebug(homeassistant) << "HA::reconnect()";

    if (m_ha_connection_state != HAConnectionState::Disconnected || !m_websocket || m_websocket->state() != QAbstractSocket::UnconnectedState) {
        return;
    }

    //qDebug(homeassistant) << "HA reconnecting";

    QUrl url = getUrl();
    if (!url.isEmpty()) {
        if (!usingSupervisor()) {
            url.setPath("/api/websocket");
            if (url.scheme() == "https" || url.scheme() == "wss") {
                url.setScheme("wss");
            } else {
                url.setScheme("ws");
            }
        }

        m_websocket->open(url);
    }
}

void HomeAssistant::sendCommand(QVariantMap commandData) {
    QJsonDocument data = QJsonDocument::fromVariant(commandData);
    m_websocket->sendTextMessage(QString(data.toJson(QJsonDocument::Compact)));
    m_last_ha_request++;    
}

long long HomeAssistant::sendRequest(QVariantMap commandData, std::function<void(const QVariantMap &)> onResult) {
    const long long reqId = ++m_last_ha_request;
    commandData.insert(QStringLiteral("id"), reqId);
    if (onResult) {
        m_pendingRequests.insert(reqId, std::move(onResult));
    }
    QJsonDocument data = QJsonDocument::fromVariant(commandData);
    m_websocket->sendTextMessage(QString(data.toJson(QJsonDocument::Compact)));
    return reqId;
}

void HomeAssistant::rebuildWatchedEntities() {
    m_settings.sync();
    QSet<QString> next;
    auto addKey = [&](const char *key, const char *fallback) {
        QString v = m_settings.value(key, QString()).toString().trimmed().toLower();
        if (v.isEmpty() && fallback && fallback[0] != '\0') {
            v = QString::fromLatin1(fallback).toLower();
        }
        if (!v.isEmpty()) next.insert(v);
    };
    addKey(HAHouseTempEntityKey, "sensor.tortoise_plc_effective_temperature");
    addKey(HAHouseHumidityEntityKey, "sensor.tortoise_plc_humidity");
    addKey(HAFloorTempEntityKey, "sensor.p1_center_temperature");
    addKey(HAShellTempEntityKey, "sensor.tortoise_shell_temperature");
    addKey(HAShellValidEntityKey, "binary_sensor.tortoise_shell_valid");
    addKey(HAHouseBoxEntityKey, "sensor.tortoise_house_box");
    addKey(HAYardBoxEntityKey, "sensor.tortoise_yard_box");
    addKey(HAThermalPositionEntityKey, "sensor.tortoise_thermal_position");
    addKey(HAThermalCameraInUseEntityKey, "sensor.esp32_p4_dev_kit_thermal_camera_in_use");
    addKey(HAYardTempEntityKey, "sensor.back_porch_sensor_temperature");
    addKey(HAYardHumidityEntityKey, "sensor.back_porch_sensor_humidity");
    addKey(HAThermostatEntityKey, "climate.tortoise_plc_tortoise_thermostat");
    addKey(HAUvSwitchEntityKey, "switch.tortoise_plc_uv_light");
    addKey(HAFanEntityKey, "");
    addKey(HAWeatherEntityKey, "weather.home");
    addKey(HAHumidityEntityKey, "");
    addKey(HATemperatureEntityKey, "");
    addKey(HAIndoorHumidityEntityKey, "");
    addKey(HAIndoorTemperatureEntityKey, "");
    addKey(HAHeaterPowerEntityKey, "");
    addKey(HAHeaterSwitchEntityKey, "");
    addKey(HALightPowerEntityKey, "");
    addKey(HALightSwitchEntityKey, "");

    const QString camEnt = cameraSelectEntity().trimmed().toLower();
    if (!camEnt.isEmpty()) next.insert(camEnt);

    next.insert(QStringLiteral("sensor.tortoise_location"));
    next.insert(QStringLiteral("sensor.tortoise_activity"));
    next.insert(QStringLiteral("sensor.tortoise_stats"));
    next.insert(QStringLiteral("input_boolean.tortoise_humidifier_low"));
    next.insert(QStringLiteral("input_select.tortoise_camera_view"));

    m_watchedEntities = std::move(next);
}

void HomeAssistant::requestAllStates(bool initialSync) {
    if (m_ha_connection_state != HAConnectionState::Connected || !m_websocket) {
        return;
    }
    rebuildWatchedEntities();
    QVariantMap req;
    req.insert(QStringLiteral("type"), QStringLiteral("get_states"));
    sendRequest(req, [this, initialSync](const QVariantMap &msg) {
        const auto result = msg.value(QStringLiteral("result")).toList();
        const int beforeCount = m_entities.size();
        for (const auto &item : result) {
            const QVariantMap itemMap = item.toMap();
            const QString entity_id = itemMap.value(QStringLiteral("entity_id")).toString();
            handleNewStateData(entity_id, itemMap, true);
        }
        if (m_entities.size() != beforeCount) {
            m_entities.sort();
            qInfo(homeassistant) << "Loaded" << m_entities.size() << "Home Assistant entities (watching" << m_watchedEntities.size() << ")";
            Q_EMIT entitiesChanged(m_entities);
        }
        m_initial_states_loaded = true;
        if (initialSync) {
            syncCameraOptionsLocked();
        }
        requestWeatherForecast();
    });
}

void HomeAssistant::toggleLightState(QString entity_id) {
    QVariantMap call_service;
    call_service.insert("type", "call_service");
    call_service.insert("domain", "switch");
    call_service.insert("service", "toggle");
    
    QVariantMap target;
    target.insert("entity_id", entity_id);
    
    call_service.insert("target", target);

    sendRequest(call_service);
}

void HomeAssistant::setCameraOptions(QStringList options, QString activeCamera) {
    m_cameraOptions = options;
    m_activeCamera = activeCamera;
    syncCameraOptionsLocked();
}

void HomeAssistant::syncCameraOptionsLocked() {
    if (!m_initial_states_loaded || m_ha_connection_state != HAConnectionState::Connected || m_cameraOptions.isEmpty()) {
        return;
    }
    QString entityId = cameraSelectEntity();
    if (entityId.isEmpty()) {
        return;
    }

    const QVariantMap cached = m_stateCache.value(entityId);
    const QString haState = cached.value(QStringLiteral("state")).toString().trimmed();
    const QStringList haOptions = cached.value(QStringLiteral("attributes")).toMap().value(QStringLiteral("options")).toStringList();

    const bool optionsChanged = (haOptions != m_cameraOptions);
    if (optionsChanged) {
        QVariantMap serviceData;
        serviceData.insert("options", m_cameraOptions);
        QVariantMap target;
        target.insert("entity_id", entityId);

        QVariantMap cmd;
        cmd.insert("type", "call_service");
        cmd.insert("domain", "input_select");
        cmd.insert("service", "set_options");
        cmd.insert("service_data", serviceData);
        cmd.insert("target", target);
        sendRequest(cmd);
    }

    // Home Assistant's input_select state is authoritative on startup/reconnect:
    // adopt HA's current camera instead of overwriting it with Terrapin's boot default.
    const bool haStateValid = !haState.isEmpty()
        && haState != QStringLiteral("unknown")
        && haState != QStringLiteral("unavailable")
        && m_cameraOptions.contains(haState, Qt::CaseInsensitive);

    if (haStateValid) {
        m_activeCamera = haState;
        if (optionsChanged) {
            selectCameraOption(haState);
        }
        Q_EMIT cameraSelectRequested(haState);
    } else if (!m_activeCamera.isEmpty() && m_cameraOptions.contains(m_activeCamera)) {
        selectCameraOption(m_activeCamera);
    }
}

void HomeAssistant::selectCameraOption(QString cameraTitle) {
    m_activeCamera = cameraTitle;
    if (m_ha_connection_state != HAConnectionState::Connected || cameraTitle.isEmpty()) {
        return;
    }
    QString entityId = cameraSelectEntity();
    if (entityId.isEmpty()) {
        return;
    }

    QVariantMap serviceData;
    serviceData.insert("option", cameraTitle);
    QVariantMap target;
    target.insert("entity_id", entityId);

    QVariantMap cmd;
    cmd.insert("type", "call_service");
    cmd.insert("domain", "input_select");
    cmd.insert("service", "select_option");
    cmd.insert("service_data", serviceData);
    cmd.insert("target", target);
    sendRequest(cmd);
}

static QString formatWeatherCondition(const QString &raw) {
    const QString s = raw.trimmed().toLower();
    if (s.isEmpty() || s == "unknown" || s == "unavailable") return QString();
    if (s == "sunny") return QStringLiteral("Sunny");
    if (s == "clear-night" || s == "clear") return QStringLiteral("Clear");
    if (s == "partlycloudy" || s == "partlycloudy-night") return QStringLiteral("Partly Cloudy");
    if (s == "cloudy") return QStringLiteral("Cloudy");
    if (s == "rainy") return QStringLiteral("Rainy");
    if (s == "pouring") return QStringLiteral("Pouring");
    if (s == "lightning") return QStringLiteral("Lightning");
    if (s == "lightning-rainy") return QStringLiteral("Storms");
    if (s == "snowy") return QStringLiteral("Snowy");
    if (s == "snowy-rainy") return QStringLiteral("Sleet");
    if (s == "fog") return QStringLiteral("Fog");
    if (s == "hail") return QStringLiteral("Hail");
    if (s == "windy" || s == "windy-variant") return QStringLiteral("Windy");
    QString out = s;
    out.replace('-', ' ');
    if (!out.isEmpty()) {
        out[0] = out[0].toUpper();
    }
    return out;
}

static QString haEntityOrDefault(const QSettings &settings, const char *key, const char *fallback) {
    QString val = settings.value(key).toString().trimmed();
    return val.isEmpty() ? QString::fromLatin1(fallback) : val;
}

void HomeAssistant::reapplyCachedStates() {
    rebuildWatchedEntities();
    for (auto it = m_stateCache.constBegin(); it != m_stateCache.constEnd(); ++it) {
        handleNewStateData(it.key(), it.value(), true);
    }
    if (m_ha_connection_state == HAConnectionState::Connected) {
        requestAllStates(false);
    }
}

bool HomeAssistant::isNightAt(const QDateTime &dtUtc) const {
    if (!m_has_location || !dtUtc.isValid()) {
        return false;
    }
    // NOAA / Meeus low-precision solar elevation (accurate to ~0.03 deg)
    constexpr double kDegToRad = 3.14159265358979323846 / 180.0;
    constexpr double kRadToDeg = 180.0 / 3.14159265358979323846;
    const double jd = static_cast<double>(dtUtc.toMSecsSinceEpoch()) / 86400000.0 + 2440587.5;
    const double n = jd - 2451545.0;
    const double L = std::fmod(std::fmod(280.460 + 0.9856474 * n, 360.0) + 360.0, 360.0);
    const double g = std::fmod(std::fmod(357.528 + 0.9856003 * n, 360.0) + 360.0, 360.0) * kDegToRad;
    const double lam = (L + 1.915 * std::sin(g) + 0.020 * std::sin(2.0 * g)) * kDegToRad;
    const double eps = (23.439 - 0.0000004 * n) * kDegToRad;
    const double dec = std::asin(std::sin(eps) * std::sin(lam));
    const double ra = std::atan2(std::cos(eps) * std::sin(lam), std::cos(lam));
    const double gmst = std::fmod(std::fmod(280.46061837 + 360.98564736629 * n, 360.0) + 360.0, 360.0);
    const double ha = std::fmod(std::fmod(gmst + m_longitude, 360.0) + 360.0, 360.0) * kDegToRad - ra;
    const double lat = m_latitude * kDegToRad;
    const double sinAlt = std::clamp(std::sin(lat) * std::sin(dec) + std::cos(lat) * std::cos(dec) * std::cos(ha), -1.0, 1.0);
    const double elevDeg = std::asin(sinAlt) * kRadToDeg;
    return elevDeg < -0.833;
}

QString HomeAssistant::adjustWeatherConditionForSun(const QString &cond, const QDateTime &dtUtc) const {
    const QString c = cond.trimmed().toLower();
    if (!m_has_location || !dtUtc.isValid() || c.isEmpty()) {
        return c;
    }
    if (isNightAt(dtUtc)) {
        if (c == QStringLiteral("partlycloudy")) return QStringLiteral("partlycloudy-night");
        if (c == QStringLiteral("sunny") || c == QStringLiteral("clear")) return QStringLiteral("clear-night");
    } else {
        if (c == QStringLiteral("clear-night")) return QStringLiteral("sunny");
        if (c == QStringLiteral("partlycloudy-night")) return QStringLiteral("partlycloudy");
    }
    return c;
}

void HomeAssistant::requestWeatherForecast() {
    if (m_ha_connection_state != HAConnectionState::Connected || !m_websocket) {
        return;
    }

    // Re-evaluate NOW weather icon day/night phase on each 15-min tick so sunset/sunrise transitions cleanly
    const QString configuredWeather = haEntityOrDefault(m_settings, HAWeatherEntityKey, "weather.home");
    if (m_has_location && m_stateCache.contains(configuredWeather)) {
        handleNewStateData(configuredWeather, m_stateCache.value(configuredWeather), true);
    }

    if (m_hourlyWeatherEntities.isEmpty()) {
        return;
    }

    m_settings.sync();
    const QString configured = m_settings.value(HAWeatherEntityKey, QStringLiteral("weather.home")).toString().trimmed();
    QString targetEnt;
    if (!configured.isEmpty() && m_hourlyWeatherEntities.contains(configured)) {
        targetEnt = configured;
    } else if (m_hourlyWeatherEntities.contains(QStringLiteral("weather.forecast_home"))) {
        targetEnt = QStringLiteral("weather.forecast_home");
    } else {
        QStringList sorted = m_hourlyWeatherEntities.values();
        sorted.sort();
        targetEnt = sorted.first();
    }

    m_forecast_entity = targetEnt;

    QVariantMap svcData;
    svcData.insert(QStringLiteral("type"), QStringLiteral("hourly"));
    QVariantMap target;
    target.insert(QStringLiteral("entity_id"), targetEnt);

    QVariantMap req;
    req.insert(QStringLiteral("type"), QStringLiteral("call_service"));
    req.insert(QStringLiteral("domain"), QStringLiteral("weather"));
    req.insert(QStringLiteral("service"), QStringLiteral("get_forecasts"));
    req.insert(QStringLiteral("return_response"), true);
    req.insert(QStringLiteral("service_data"), svcData);
    req.insert(QStringLiteral("target"), target);
    sendRequest(req, [this](const QVariantMap &msg) {
        if (msg.value(QStringLiteral("success")).toBool()) {
            handleWeatherForecastResponse(msg.value(QStringLiteral("result")).toMap());
        }
    });
}

void HomeAssistant::handleWeatherForecastResponse(const QVariantMap &resultObj) {
    const QVariantMap response = resultObj.value(QStringLiteral("response")).toMap();
    if (response.isEmpty()) {
        return;
    }

    QVariantMap entityObj = response.value(m_forecast_entity).toMap();
    if (entityObj.isEmpty()) {
        entityObj = response.constBegin().value().toMap();
    }
    const QVariantList forecast = entityObj.value(QStringLiteral("forecast")).toList();
    if (forecast.isEmpty()) {
        return;
    }

    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
    auto pickTarget = [&](qint64 targetSec, qint64 minSec, qint64 maxSec,
                          QString &outCond, double &outTemp, bool &outHasTemp, bool &outHas) {
        qint64 bestDist = std::numeric_limits<qint64>::max();
        for (const QVariant &itemVar : forecast) {
            const QVariantMap item = itemVar.toMap();
            const QString dtStr = item.value(QStringLiteral("datetime")).toString();
            const QDateTime dt = QDateTime::fromString(dtStr, Qt::ISODate).toUTC();
            if (!dt.isValid()) continue;
            const qint64 diffSec = nowUtc.secsTo(dt);
            if (diffSec < minSec || diffSec > maxSec) continue;
            const qint64 dist = std::llabs(diffSec - targetSec);
            if (dist < bestDist) {
                const QString cond = adjustWeatherConditionForSun(
                    item.value(QStringLiteral("condition")).toString(), dt);
                if (cond.isEmpty()) continue;
                bestDist = dist;
                outCond = cond;
                outHas = true;
                bool ok = false;
                double t = item.value(QStringLiteral("temperature")).toDouble(&ok);
                if (ok && std::isfinite(t)) {
                    outTemp = t;
                    outHasTemp = true;
                } else {
                    outHasTemp = false;
                }
            }
        }
    };

    QString cond3h, cond6h;
    double temp3h = 0.0, temp6h = 0.0;
    bool hasTemp3h = false, has3h = false;
    bool hasTemp6h = false, has6h = false;

    pickTarget(3 * 3600, 90 * 60, 270 * 60, cond3h, temp3h, hasTemp3h, has3h);
    pickTarget(6 * 3600, 270 * 60, 450 * 60, cond6h, temp6h, hasTemp6h, has6h);

    if (has3h || has6h) {
        qInfo(homeassistant).noquote()
            << "Hourly forecast (" << m_forecast_entity << "):"
            << "+3h=" << cond3h << (hasTemp3h ? QString::number(temp3h, 'f', 0) + "°" : "")
            << "+6h=" << cond6h << (hasTemp6h ? QString::number(temp6h, 'f', 0) + "°" : "");
        Q_EMIT weatherForecastReceived(cond3h, temp3h, hasTemp3h, has3h,
                                       cond6h, temp6h, hasTemp6h, has6h);
    }
}

static void parseTortoiseBox(SensorValue &sensorValue, const QString &stateStr, const QVariantMap &attributes) {
    const QString lowered = stateStr.trimmed().toLower();
    const bool attrValid = attributes.contains(QStringLiteral("valid"))
        ? attributes.value(QStringLiteral("valid")).toBool()
        : (!lowered.isEmpty() && lowered != QStringLiteral("none") &&
           lowered != QStringLiteral("unknown") && lowered != QStringLiteral("unavailable"));
    bool okCx = false, okCy = false;
    double cx = attributes.value(QStringLiteral("cx_pct")).toDouble(&okCx);
    double cy = attributes.value(QStringLiteral("cy_pct")).toDouble(&okCy);
    if (!okCx || !okCy) {
        const QStringList parts = stateStr.split(',');
        if (parts.size() >= 2) {
            cx = parts[0].trimmed().toDouble(&okCx);
            cy = parts[1].trimmed().toDouble(&okCy);
        }
    }
    bool okX1 = false, okY1 = false, okX2 = false, okY2 = false;
    double x1 = attributes.value(QStringLiteral("x1_pct")).toDouble(&okX1);
    double y1 = attributes.value(QStringLiteral("y1_pct")).toDouble(&okY1);
    double x2 = attributes.value(QStringLiteral("x2_pct")).toDouble(&okX2);
    double y2 = attributes.value(QStringLiteral("y2_pct")).toDouble(&okY2);
    bool okW = false, okH = false;
    double w = attributes.value(QStringLiteral("w_pct")).toDouble(&okW);
    double h = attributes.value(QStringLiteral("h_pct")).toDouble(&okH);

    const bool validBox = attrValid && okCx && okCy && std::isfinite(cx) && std::isfinite(cy) &&
                          cx >= 0.0 && cx <= 100.0 && cy >= 0.0 && cy <= 100.0;
    sensorValue.box_valid = validBox;
    if (validBox) {
        sensorValue.box_cx_pct = cx;
        sensorValue.box_cy_pct = cy;
        if (okX1 && okY1 && okX2 && okY2 &&
            std::isfinite(x1) && std::isfinite(y1) && std::isfinite(x2) && std::isfinite(y2)) {
            sensorValue.box_x1_pct = x1;
            sensorValue.box_y1_pct = y1;
            sensorValue.box_x2_pct = x2;
            sensorValue.box_y2_pct = y2;
            sensorValue.box_w_pct = okW && std::isfinite(w) ? w : std::max(0.0, x2 - x1);
            sensorValue.box_h_pct = okH && std::isfinite(h) ? h : std::max(0.0, y2 - y1);
        } else {
            sensorValue.box_x1_pct = cx;
            sensorValue.box_y1_pct = cy;
            sensorValue.box_x2_pct = cx;
            sensorValue.box_y2_pct = cy;
            sensorValue.box_w_pct = 0.0;
            sensorValue.box_h_pct = 0.0;
        }
        bool okS = false;
        double sc = attributes.value(QStringLiteral("score")).toDouble(&okS);
        if (okS && std::isfinite(sc)) {
            sensorValue.box_score = sc;
        }
        QString cam = attributes.value(QStringLiteral("camera")).toString().trimmed();
        if (!cam.isEmpty()) {
            sensorValue.box_camera = cam;
        }
        bool okTs = false;
        double ts = attributes.value(QStringLiteral("ts")).toDouble(&okTs);
        if (okTs && std::isfinite(ts) && ts > 0.0) {
            sensorValue.box_ts = ts;
        } else if (sensorValue.last_update.isValid()) {
            sensorValue.box_ts = sensorValue.last_update.toMSecsSinceEpoch() / 1000.0;
        }
    }
}

void HomeAssistant::handleNewStateData(QString entity_id, QVariantMap state, bool deferEntityEmit) {
    bool entitiesUpdated = false;
    if (!entity_id.isEmpty()) {
        if (!m_entitySet.contains(entity_id)) {
            m_entitySet.insert(entity_id);
            m_entities.append(entity_id);
            entitiesUpdated = true;
        }
    }

    const QVariantMap attributes = state.value("attributes").toMap();
    if (entity_id == QStringLiteral("zone.home")) {
        bool okLat = false, okLon = false;
        const double lat = attributes.value(QStringLiteral("latitude")).toDouble(&okLat);
        const double lon = attributes.value(QStringLiteral("longitude")).toDouble(&okLon);
        if (okLat && okLon && std::isfinite(lat) && std::isfinite(lon)) {
            m_latitude = lat;
            m_longitude = lon;
            m_has_location = true;
        }
    }
    if (entity_id.startsWith(QStringLiteral("weather."))) {
        const int supportedFeatures = attributes.value("supported_features").toInt();
        if ((supportedFeatures & 2) != 0) {
            m_hourlyWeatherEntities.insert(entity_id);
        }
    }

    const QString idLower = entity_id.toLower();
    if (!m_watchedEntities.contains(idLower)) {
        if (entitiesUpdated && !deferEntityEmit) {
            m_entities.sort();
            Q_EMIT entitiesChanged(m_entities);
        }
        return;
    }

    m_stateCache.insert(entity_id, state);

    QString camEntity = cameraSelectEntity();
    if (!deferEntityEmit && !camEntity.isEmpty() && entity_id == camEntity) {
        QString selected = state.value("state").toString();
        if (!selected.isEmpty() && selected != QStringLiteral("unknown") && selected != QStringLiteral("unavailable")) {
            m_activeCamera = selected;
            Q_EMIT cameraSelectRequested(selected);
        }
    }

    SensorValue sensorValue;

    sensorValue.sensor_type = SensorTypes::SensorType::None;

    sensorValue.id = entity_id;

    if (state.contains("last_updated")) {
        sensorValue.last_update = state.value("last_updated").toDateTime();
    }

    const QString stateStr = state.value("state").toString();

    if (entity_id.startsWith(QStringLiteral("climate."))) {
        sensorValue.sensor_type = SensorTypes::SensorType::Climate;
        QString action = attributes.value("hvac_action").toString().trimmed().toLower();
        if (action.isEmpty() || action == QStringLiteral("unknown") || action == QStringLiteral("unavailable")) {
            action = QStringLiteral("idle");
        }
        sensorValue.hvac_action = action;
        QString preset = attributes.value("preset_mode").toString().trimmed();
        if (preset == QStringLiteral("none") || preset == QStringLiteral("unknown") || preset == QStringLiteral("unavailable")) {
            preset.clear();
        }
        sensorValue.preset_mode = preset;
        bool ok = false;
        double low = attributes.value("target_temp_low").toDouble(&ok);
        if (ok) {
            sensorValue.target_temp_low = low;
        }
        double high = attributes.value("target_temp_high").toDouble(&ok);
        if (ok) {
            sensorValue.target_temp_high = high;
        }
        double cur = attributes.value("current_temperature").toDouble(&ok);
        if (ok) {
            sensorValue.temperature = cur;
        }
    } else if (entity_id.startsWith(QStringLiteral("weather."))) {
        sensorValue.sensor_type = SensorTypes::SensorType::Weather;
        const int supportedFeatures = attributes.value("supported_features").toInt();
        if ((supportedFeatures & 2) != 0) {
            m_hourlyWeatherEntities.insert(entity_id);
        }
        const QString rawCond = adjustWeatherConditionForSun(stateStr, QDateTime::currentDateTimeUtc());
        QString cond = formatWeatherCondition(rawCond);
        if (!cond.isEmpty()) {
            sensorValue.weather_condition = cond;
            sensorValue.weather_condition_raw = rawCond;
        }
        bool ok = false;
        double t = attributes.value("temperature").toDouble(&ok);
        if (ok) {
            sensorValue.temperature = t;
        }
        double h = attributes.value("humidity").toDouble(&ok);
        if (ok) {
            sensorValue.humidity = h;
        }
    } else if (entity_id.startsWith(QStringLiteral("switch.")) ||
               entity_id.startsWith(QStringLiteral("fan.")) ||
               entity_id.startsWith(QStringLiteral("binary_sensor."))) {
        sensorValue.sensor_type = SensorTypes::SensorType::Power;
        if (stateStr == QStringLiteral("on")) {
            sensorValue.state = true;
        } else if (stateStr == QStringLiteral("off")) {
            sensorValue.state = false;
        } else if ((stateStr == QStringLiteral("unknown") ||
                    stateStr == QStringLiteral("unavailable") ||
                    stateStr.isEmpty()) &&
                   entity_id.compare(haEntityOrDefault(m_settings, HAShellValidEntityKey,
                                         "binary_sensor.tortoise_shell_valid"),
                                     Qt::CaseInsensitive) == 0) {
            // Fail-safe for thermal shell validity only: hide shell temp if sensor goes unavailable.
            sensorValue.state = false;
        }
    } else if (entity_id.compare(haEntityOrDefault(m_settings, HAHouseBoxEntityKey,
                                     "sensor.tortoise_house_box"),
                                 Qt::CaseInsensitive) == 0) {
        sensorValue.sensor_type = SensorTypes::SensorType::HouseBox;
        parseTortoiseBox(sensorValue, stateStr, attributes);
    } else if (entity_id.compare(haEntityOrDefault(m_settings, HAYardBoxEntityKey,
                                     "sensor.tortoise_yard_box"),
                                 Qt::CaseInsensitive) == 0) {
        sensorValue.sensor_type = SensorTypes::SensorType::YardBox;
        parseTortoiseBox(sensorValue, stateStr, attributes);
    } else if (entity_id.compare(haEntityOrDefault(m_settings, HAThermalPositionEntityKey,
                                     "sensor.tortoise_thermal_position"),
                                 Qt::CaseInsensitive) == 0 ||
               (attributes.contains(QStringLiteral("x_pct")) && attributes.contains(QStringLiteral("y_pct")))) {
        sensorValue.sensor_type = SensorTypes::SensorType::ThermalPosition;
        const QString lowered = stateStr.trimmed().toLower();
        bool validPos = false;
        double xPct = 0.0;
        double yPct = 0.0;
        if (!lowered.isEmpty() && lowered != QStringLiteral("none") &&
            lowered != QStringLiteral("unknown") && lowered != QStringLiteral("unavailable") &&
            (!attributes.contains(QStringLiteral("valid")) || attributes.value(QStringLiteral("valid")).toBool())) {
            bool okX = false;
            bool okY = false;
            if (attributes.contains(QStringLiteral("cx_pct")) && attributes.contains(QStringLiteral("cy_pct"))) {
                xPct = attributes.value(QStringLiteral("cx_pct")).toDouble(&okX);
                yPct = attributes.value(QStringLiteral("cy_pct")).toDouble(&okY);
            } else if (attributes.contains(QStringLiteral("x_pct")) && attributes.contains(QStringLiteral("y_pct"))) {
                xPct = attributes.value(QStringLiteral("x_pct")).toDouble(&okX);
                yPct = attributes.value(QStringLiteral("y_pct")).toDouble(&okY);
            }
            if (!okX || !okY) {
                const QStringList parts = stateStr.split(',');
                if (parts.size() >= 2) {
                    xPct = parts[0].trimmed().toDouble(&okX);
                    yPct = parts[1].trimmed().toDouble(&okY);
                }
            }
            if (okX && okY && std::isfinite(xPct) && std::isfinite(yPct) &&
                xPct >= 0.0 && xPct <= 100.0 && yPct >= 0.0 && yPct <= 100.0) {
                validPos = true;
            }
        }
        sensorValue.thermal_position_valid = validPos;
        if (validPos) {
            sensorValue.thermal_x_pct = xPct;
            sensorValue.thermal_y_pct = yPct;
            bool okS = false;
            double sc = attributes.value(QStringLiteral("score")).toDouble(&okS);
            if (okS && std::isfinite(sc)) {
                sensorValue.thermal_score = sc;
            }
        }
    } else if (entity_id.compare(haEntityOrDefault(m_settings, HAThermalCameraInUseEntityKey,
                                     "sensor.esp32_p4_dev_kit_thermal_camera_in_use"),
                                 Qt::CaseInsensitive) == 0) {
        sensorValue.sensor_type = SensorTypes::SensorType::TextValue;
        const QString trimmed = stateStr.trimmed();
        if (trimmed.compare(QStringLiteral("unknown"), Qt::CaseInsensitive) == 0 ||
            trimmed.compare(QStringLiteral("unavailable"), Qt::CaseInsensitive) == 0) {
            sensorValue.text_value = QString();
        } else {
            sensorValue.text_value = trimmed;
        }
    } else if (entity_id.compare(QStringLiteral("sensor.tortoise_location"), Qt::CaseInsensitive) == 0) {
        const QString trimmed = stateStr.trimmed();
        if (!trimmed.isEmpty() &&
            trimmed.compare(QStringLiteral("unknown"), Qt::CaseInsensitive) != 0 &&
            trimmed.compare(QStringLiteral("unavailable"), Qt::CaseInsensitive) != 0) {
            sensorValue.sensor_type = SensorTypes::SensorType::TextValue;
            sensorValue.text_value = trimmed;
        }
    } else if (entity_id.compare(QStringLiteral("sensor.tortoise_activity"), Qt::CaseInsensitive) == 0) {
        const QString trimmed = stateStr.trimmed();
        if (trimmed.compare(QStringLiteral("unknown"), Qt::CaseInsensitive) != 0 &&
            trimmed.compare(QStringLiteral("unavailable"), Qt::CaseInsensitive) != 0) {
            sensorValue.sensor_type = SensorTypes::SensorType::ActivityLog;
            sensorValue.activity_status = attributes.value(QStringLiteral("status")).toString().trimmed();
            QVariantList parsed;
            const QVariantList rawEvents = attributes.value(QStringLiteral("events")).toList();
            for (const QVariant &ev : rawEvents) {
                const QVariantMap em = ev.toMap();
                const QString text = em.value(QStringLiteral("text")).toString().trimmed();
                if (text.isEmpty()) continue;
                const QString kind = em.value(QStringLiteral("kind")).toString().trimmed();
                const bool display = em.contains(QStringLiteral("display"))
                    ? em.value(QStringLiteral("display")).toBool()
                    : true;
                const QString tsStr = em.value(QStringLiteral("ts")).toString().trimmed();
                QDateTime dt = QDateTime::fromString(tsStr, Qt::ISODateWithMs);
                if (!dt.isValid()) {
                    dt = QDateTime::fromString(tsStr, Qt::ISODate);
                }
                QString timeLabel;
                qint64 tsMs = 0;
                if (dt.isValid()) {
                    const QDateTime localDt = dt.toLocalTime();
                    timeLabel = localDt.toString(QStringLiteral("h:mm AP"));
                    tsMs = localDt.toMSecsSinceEpoch();
                }
                QVariantMap item;
                item.insert(QStringLiteral("time"), timeLabel);
                item.insert(QStringLiteral("text"), text);
                item.insert(QStringLiteral("kind"), kind.isEmpty() ? QStringLiteral("info") : kind);
                item.insert(QStringLiteral("display"), display);
                item.insert(QStringLiteral("tsMs"), tsMs);
                parsed.append(item);
            }
            sensorValue.activity_events = parsed;
        }
    } else if (entity_id.compare(QStringLiteral("sensor.tortoise_stats"), Qt::CaseInsensitive) == 0) {
        const QString trimmed = stateStr.trimmed();
        if (trimmed.compare(QStringLiteral("unknown"), Qt::CaseInsensitive) != 0 &&
            trimmed.compare(QStringLiteral("unavailable"), Qt::CaseInsensitive) != 0) {
            sensorValue.sensor_type = SensorTypes::SensorType::StatsSlides;
            QVariantList parsed;
            const QVariantList rawSlides = attributes.value(QStringLiteral("slides")).toList();
            for (const QVariant &sv : rawSlides) {
                const QVariantMap sm = sv.toMap();
                const QString title = sm.value(QStringLiteral("title")).toString().trimmed();
                const QString body = sm.value(QStringLiteral("body")).toString().trimmed();
                if (title.isEmpty() && body.isEmpty()) continue;
                const QString kicker = sm.value(QStringLiteral("kicker")).toString().trimmed();
                QVariantMap item;
                item.insert(QStringLiteral("id"), sm.value(QStringLiteral("id")).toString().trimmed());
                item.insert(QStringLiteral("kicker"), kicker.isEmpty() ? QStringLiteral("PICKLE STATS") : kicker);
                item.insert(QStringLiteral("title"), title);
                item.insert(QStringLiteral("body"), body);
                item.insert(QStringLiteral("live"), true);
                parsed.append(item);
            }
            sensorValue.stats_slides = parsed;
        }
    } else if (attributes.contains("device_class")) {
        auto device_class = attributes.value("device_class").toString();

        if (device_class == "humidity") {
            sensorValue.sensor_type = SensorTypes::SensorType::Humidity;
            bool ok = false;
            double val = stateStr.toDouble(&ok);
            if (ok && std::isfinite(val)) {
                sensorValue.humidity = val;
            }
        } else if (device_class == "temperature") {
            sensorValue.sensor_type = SensorTypes::SensorType::Temperature;
            bool ok = false;
            double val = stateStr.toDouble(&ok);
            if (ok && std::isfinite(val)) {
                sensorValue.temperature = val;
            }
        } else if (device_class == "switch" || device_class == "outlet") {
            sensorValue.sensor_type = SensorTypes::SensorType::Power;
            if (stateStr == "on" || stateStr == "off") {
                sensorValue.state = (stateStr == "on");
            }
        } else if (device_class == "power") {
            sensorValue.sensor_type = SensorTypes::SensorType::Power;
            bool ok = false;
            double val = stateStr.toDouble(&ok);
            if (ok && std::isfinite(val)) {
                sensorValue.current_power = val;
            }
        }
    } else {
        if (sensorValue.id == "input_select.tortoise_camera_view") {
            sensorValue.sensor_type = SensorTypes::SensorType::CameraSwitcher;
            if (state.contains("state")) {
                sensorValue.current_camera = stateStr;
            }
            if (attributes.contains("options")) {
                sensorValue.camera_options = attributes.value("options").toStringList();
            }
        } else if (sensorValue.id == "input_boolean.tortoise_humidifier_low") {
            sensorValue.sensor_type = SensorTypes::SensorType::Humidifier;
            if (stateStr == "on" || stateStr == "off") {
                sensorValue.state = (stateStr == "on");
            }
        } else if (entity_id.startsWith(QStringLiteral("sensor."))) {
            bool ok = false;
            double val = stateStr.toDouble(&ok);
            const QString unit = attributes.value("unit_of_measurement").toString();
            const bool looksTemp = unit.contains(QStringLiteral("°")) || unit == QStringLiteral("F") || unit == QStringLiteral("C") ||
                                   entity_id.contains(QStringLiteral("temp"), Qt::CaseInsensitive);
            const bool looksHum = unit == QStringLiteral("%") && entity_id.contains(QStringLiteral("humid"), Qt::CaseInsensitive);
            if (looksTemp) {
                sensorValue.sensor_type = SensorTypes::SensorType::Temperature;
                if (ok && std::isfinite(val)) {
                    sensorValue.temperature = val;
                }
            } else if (looksHum) {
                sensorValue.sensor_type = SensorTypes::SensorType::Humidity;
                if (ok && std::isfinite(val)) {
                    sensorValue.humidity = val;
                }
            }
        }
    }

    if (sensorValue.sensor_type != SensorTypes::SensorType::None) {
        // don't emit a signal at all unless the type is known
        Q_EMIT sensorDataReceived(sensorValue);
    }

    if (entitiesUpdated && !deferEntityEmit) {
        m_entities.sort();
        Q_EMIT entitiesChanged(m_entities);
    }
}

/*
 * Avahi/MDNS slots
 *
 */

void HomeAssistant::discoveredService(QVariantMap txt) { 
    if (!haEnabled() || !mdnsEnabled()) {
        return;
    }
    
    if (txt.contains("external_url")) {
        m_external_url = txt.value("external_url").toUrl();
        #if defined(QT_DEBUG)
        //qDebug(homeassistant) << "external HA url:" << m_external_url;
        #endif
    }
    if (txt.contains("internal_url")) {
        m_internal_url = txt.value("internal_url").toUrl();
        #if defined(QT_DEBUG)
        //qDebug(homeassistant) << "internal HA url:" << m_internal_url;
        #endif
    }
    if (txt.contains("requires_api_password")) {
        m_requires_api_password = txt.value("requires_api_password").toString() == "True" ? true : false;
    }
    if (txt.contains("version")) {
        m_version = txt.value("version").toString();
    }
    if (txt.contains("uuid")) {
        m_uuid = txt.value("uuid").toUuid();
    }
    if (txt.contains("location_name")) {
        m_location_name = txt.value("location_name").toString();
    }

    QTimer::singleShot(100, this, &HomeAssistant::reconnect);
}

/*
 * QWebSocket slots
 *
 */
void HomeAssistant::onWSConnected() {
    //qDebug(homeassistant) << "HA connected";
}

void HomeAssistant::onWSClosed() {    
    m_ha_connection_state = HAConnectionState::Disconnected;
    m_initial_states_loaded = false;
    m_pendingRequests.clear();
    
    //qDebug(homeassistant) << "HA disconnected";

    QTimer::singleShot(5000, this, &HomeAssistant::reconnect);
}

void HomeAssistant::onWSTextMessageReceived(QString message) {    
    QJsonParseError parseError;

    QJsonDocument jsonResponse = QJsonDocument::fromJson(message.toUtf8(), &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        //qDebug(homeassistant) << "invalid response: " << parseError.errorString();
        return;
    }

    auto m = jsonResponse.toVariant().toMap();

    auto resp_type = m.value("type").toString();
    const long long id = m.value("id").toLongLong();

    switch (m_ha_connection_state) {
        case HAConnectionState::Disconnected: {
            m_last_ha_request = 0;
            m_pendingRequests.clear();

            if (resp_type == "auth_required") {
                QVariantMap auth;
                auth.insert("type", "auth");

                QString token = getToken();
                if (m_requires_api_password && token.isEmpty()) {
                    qCritical(homeassistant) << "HomeAssistant requires a token, set token in:" << m_settings.fileName();
                    return;
                }

                auth.insert("access_token", token);
                sendCommand(auth);

                m_ha_connection_state = HAConnectionState::Authentication;
            }
            break;
        }
        case HAConnectionState::Authentication: {
            if (resp_type == "auth_ok") {
                m_ha_connection_state = HAConnectionState::Connected;
                m_initial_states_loaded = false;

                QVariantMap subscribe_events;
                subscribe_events.insert("type", "subscribe_events");
                subscribe_events.insert("event_type", "state_changed");
                sendRequest(subscribe_events);

                requestAllStates(true);
                return;
            }
            else if (resp_type == "auth_invalid") {
                auto errMsg = m.value("message").toString();
                qCritical(homeassistant).noquote() << "HomeAssistant auth failed:" << errMsg;
                m_ha_connection_state = HAConnectionState::Disconnected;
                m_websocket->close();
                return;
            }
            break;
        }
        case HAConnectionState::Connected: {
            if (resp_type == "result") {
                auto it = m_pendingRequests.find(id);
                if (it != m_pendingRequests.end()) {
                    auto cb = std::move(it.value());
                    m_pendingRequests.erase(it);
                    if (cb) {
                        cb(m);
                    }
                }
                return;
            }

            if (resp_type == "event") {
                QVariantMap event =  m.value("event").toMap();
                QVariantMap data = event.value("data").toMap();
                QString entity_id = data.value("entity_id").toString();
                QVariantMap new_state = data.value("new_state").toMap();

                handleNewStateData(entity_id, new_state);

                return;
            }
            break;
        }
    }
}
