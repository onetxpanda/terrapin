/*
 * This class acts as a layer between the UI+notification systesm, and the
 * BLE and Home Assistant layers. It accounts for minor differences in the
 * way Home Assistant uses separate "entities" for information coming from
 * each device. For example, a smart plug might have an entity for the plug
 * on/off state, and an entity for the power usage (generally measured in
 * watts).
 * 
 * Bluetooth devices generally will either advertise all relevant values
 * as part of the service or manufacturer data, or respond to specific
 * commands
 *
 *
 */
#include <algorithm>
#include <cmath>
#include <iostream>

#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

#include "sensors.hpp"

Q_DECLARE_LOGGING_CATEGORY(sensors)
Q_LOGGING_CATEGORY(sensors, "sensors")

Sensors::Sensors(QQuickItem* parent): QQuickItem{parent} {}

Sensors::~Sensors() {
    m_state_check_timer.stop();
    m_watchdog.stop();

    if (m_avahi) {
        m_avahi->stop();
    }
    if (m_avahi_thread.isRunning()) {
        m_avahi_thread.quit();
        m_avahi_thread.wait();
    }
    delete m_avahi;
    m_avahi = nullptr;

    if (m_home_assistant_thread.isRunning()) {
        m_home_assistant_thread.quit();
        m_home_assistant_thread.wait();
    }
    delete m_home_assistant;
    m_home_assistant = nullptr;

#if defined(USE_BLE_BRIDGE)
    if (m_ble_bridge_thread.isRunning()) {
        m_ble_bridge_thread.quit();
        m_ble_bridge_thread.wait();
    }
    delete m_ble_bridge;
    m_ble_bridge = nullptr;
#endif
}

void Sensors::run() {
    #if defined(USE_BLE_BRIDGE)
    m_ble_bridge = new BLEBridge;
    m_ble_bridge_thread.setObjectName(m_ble_bridge->metaObject()->className());
    m_ble_bridge->moveToThread(&m_ble_bridge_thread);
    QObject::connect(m_ble_bridge, &BLEBridge::ble_address_discovered, this, &Sensors::bleAddressDiscovered);
    QObject::connect(m_ble_bridge, &BLEBridge::sensor_data_received, this, &Sensors::process);
    QObject::connect(&m_ble_bridge_thread, &QThread::started, m_ble_bridge, &BLEBridge::event_loop);
    #endif

    m_home_assistant = new HomeAssistant;
    m_home_assistant_thread.setObjectName(m_home_assistant->metaObject()->className());
    m_home_assistant->moveToThread(&m_home_assistant_thread);
    QObject::connect(m_home_assistant, &HomeAssistant::entitiesChanged, this, &Sensors::entitiesChanged);
    QObject::connect(m_home_assistant, &HomeAssistant::sensorDataReceived, this, &Sensors::process);
    QObject::connect(m_home_assistant, &HomeAssistant::cameraSelectRequested, this, &Sensors::cameraSelectRequested);
    QObject::connect(&m_home_assistant_thread, &QThread::started, m_home_assistant, &HomeAssistant::setup);

    m_avahi = new Avahi(HAMDNSService);
    m_avahi_thread.setObjectName(m_avahi->metaObject()->className());
    m_avahi->moveToThread(&m_avahi_thread);
    QObject::connect(&m_avahi_thread, &QThread::started, m_avahi, &Avahi::event_loop);
    QObject::connect(m_avahi, &Avahi::discoveredService, m_home_assistant, &HomeAssistant::discoveredService);

#if defined(USE_BLE_BRIDGE)
    m_ble_bridge_thread.start();
#endif

    m_home_assistant_thread.start();
    m_avahi_thread.start();

    m_state_check_timer.setSingleShot(false);
    m_state_check_timer.start(1000);
    QObject::connect(&m_state_check_timer, &QTimer::timeout, this, &Sensors::stateCheck);

    m_watchdog.setSingleShot(false);
    m_watchdog.start(1000);
    QObject::connect(&m_watchdog, &QTimer::timeout, this, &Sensors::watchdog);

    m_boot_time = QDateTime::currentDateTime();
    m_elapsedTimer.start();
    loadActivityLog();
}

void Sensors::loadActivityLog() {
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    m_activity_date = today;
    m_activity_log.clear();
    m_awake_logged_date = m_settings.value(QStringLiteral("activityLog/awakeLoggedDate")).toString();

    const int schemaVer = m_settings.value(QStringLiteral("activityLog/schemaVersion"), 0).toInt();
    const QString storedDate = m_settings.value(QStringLiteral("activityLog/date")).toString();
    if (schemaVer >= 2 && storedDate == today) {
        const QByteArray raw = m_settings.value(QStringLiteral("activityLog/items")).toByteArray();
        const QJsonDocument doc = QJsonDocument::fromJson(raw);
        if (doc.isArray()) {
            for (const QJsonValue &v : doc.array()) {
                if (!v.isObject()) continue;
                const QJsonObject o = v.toObject();
                const QString text = o.value(QStringLiteral("text")).toString().trimmed();
                if (text.isEmpty()) continue;
                QVariantMap item;
                item.insert(QStringLiteral("time"), o.value(QStringLiteral("time")).toString());
                item.insert(QStringLiteral("text"), text);
                item.insert(QStringLiteral("kind"), o.value(QStringLiteral("kind")).toString(QStringLiteral("info")));
                item.insert(QStringLiteral("tsMs"), static_cast<qint64>(o.value(QStringLiteral("tsMs")).toDouble(0)));
                m_activity_log.append(item);
            }
        }
    } else if (schemaVer < 2) {
        // Clear legacy v1 log entries (thermostat/UV/duplicate blips) once on upgrade
        m_awake_logged_date.clear();
        saveActivityLog();
    }
    Q_EMIT activityLogChanged();
}

void Sensors::saveActivityLog() {
    QJsonArray arr;
    for (const QVariant &v : m_activity_log) {
        const QVariantMap m = v.toMap();
        QJsonObject o;
        o.insert(QStringLiteral("time"), m.value(QStringLiteral("time")).toString());
        o.insert(QStringLiteral("text"), m.value(QStringLiteral("text")).toString());
        o.insert(QStringLiteral("kind"), m.value(QStringLiteral("kind")).toString());
        o.insert(QStringLiteral("tsMs"), static_cast<qint64>(m.value(QStringLiteral("tsMs")).toLongLong()));
        arr.append(o);
    }
    m_settings.setValue(QStringLiteral("activityLog/schemaVersion"), 2);
    m_settings.setValue(QStringLiteral("activityLog/date"), m_activity_date);
    m_settings.setValue(QStringLiteral("activityLog/awakeLoggedDate"), m_awake_logged_date);
    m_settings.setValue(QStringLiteral("activityLog/items"),
                        QJsonDocument(arr).toJson(QJsonDocument::Compact));
    m_settings.sync();
}

void Sensors::ensureActivityLogToday() {
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    if (m_activity_date != today) {
        m_activity_date = today;
        m_activity_log.clear();
        m_awake_logged_date.clear();
        saveActivityLog();
        Q_EMIT activityLogChanged();
    }
}

static QDateTime parseHaIsoTimestamp(const QString &raw) {
    const QString s = raw.trimmed();
    if (s.isEmpty()) return QDateTime();
    QDateTime dt = QDateTime::fromString(s, Qt::ISODateWithMs);
    if (!dt.isValid()) {
        dt = QDateTime::fromString(s, Qt::ISODate);
    }
    if (dt.isValid()) {
        return dt.toLocalTime();
    }
    return QDateTime();
}

void Sensors::appendActivityEvent(const QString &text, const QString &kind, const QDateTime &atTime) {
    const QString clean = text.trimmed();
    if (clean.isEmpty()) {
        return;
    }
    ensureActivityLogToday();
    const QDateTime eventDt = (atTime.isValid() && atTime.toLocalTime().date() == QDate::currentDate())
        ? atTime.toLocalTime()
        : QDateTime::currentDateTime();
    const qint64 tsMs = eventDt.toMSecsSinceEpoch();
    if (!m_activity_log.isEmpty()) {
        const QVariantMap last = m_activity_log.last().toMap();
        const QString lastText = last.value(QStringLiteral("text")).toString();
        const qint64 lastTs = last.value(QStringLiteral("tsMs")).toLongLong();
        // Suppress identical back-to-back events within 5 minutes (300000 ms)
        if (lastText == clean && std::abs(tsMs - lastTs) < 300000) {
            return;
        }
    }
    QVariantMap item;
    item.insert(QStringLiteral("time"), eventDt.toString(QStringLiteral("h:mm AP")));
    item.insert(QStringLiteral("text"), clean);
    item.insert(QStringLiteral("kind"), kind.isEmpty() ? QStringLiteral("info") : kind);
    item.insert(QStringLiteral("tsMs"), tsMs);
    m_activity_log.append(item);
    std::stable_sort(m_activity_log.begin(), m_activity_log.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("tsMs")).toLongLong() <
               b.toMap().value(QStringLiteral("tsMs")).toLongLong();
    });
    while (m_activity_log.size() > 24) {
        m_activity_log.removeFirst();
    }
    saveActivityLog();
    Q_EMIT activityLogChanged();
}

void Sensors::upsertActivityEvent(const QString &text, const QString &kind, const QDateTime &atTime) {
    const QString clean = text.trimmed();
    if (clean.isEmpty()) return;
    ensureActivityLogToday();
    for (int i = m_activity_log.size() - 1; i >= 0; --i) {
        if (m_activity_log[i].toMap().value(QStringLiteral("text")).toString() == clean) {
            m_activity_log.removeAt(i);
        }
    }
    appendActivityEvent(clean, kind, atTime);
}

void Sensors::removeActivityEventByText(const QString &text) {
    const QString clean = text.trimmed();
    if (clean.isEmpty()) return;
    ensureActivityLogToday();
    bool removed = false;
    for (int i = m_activity_log.size() - 1; i >= 0; --i) {
        if (m_activity_log[i].toMap().value(QStringLiteral("text")).toString() == clean) {
            m_activity_log.removeAt(i);
            removed = true;
        }
    }
    if (removed) {
        saveActivityLog();
        Q_EMIT activityLogChanged();
    }
}

void Sensors::stateCheck() {
    QDateTime _date = QDateTime::currentDateTime();
    ensureActivityLogToday();

    // todo: this should be a setting rather than a constant, it depends heavily on where the sensor
    // value is coming from and the type of connection involved (local/remote networking, zigbee/zwave/thread)
    int tenSeconds = 10000;
    int twentySeconds = 20000;
    int oneMinute = 60000;
    int fiveMinutes = 300000;

    if (m_house_box_raw_valid) {
        const double nowSec = QDateTime::currentMSecsSinceEpoch() / 1000.0;
        const bool fresh = (m_house_box_ts > 0.0) && ((nowSec - m_house_box_ts) <= 30.0);
        if (fresh != m_has_house_box) {
            m_has_house_box = fresh;
            Q_EMIT hudTelemetryChanged();
        }
    } else if (m_has_house_box) {
        m_has_house_box = false;
        Q_EMIT hudTelemetryChanged();
    }

    if (m_boot_time.isValid() && m_boot_time.msecsTo(_date) >= oneMinute) {        
        if (!m_lastLightPowerUpdate.isValid() || m_lastLightPowerUpdate.msecsTo(_date) >= twentySeconds) {
            m_lightPowerState = SensorTypes::State::Missing;
            Q_EMIT lightPowerStateChanged();
        }
        
        if (!m_lastHeaterPowerUpdate.isValid() || m_lastHeaterPowerUpdate.msecsTo(_date) >= twentySeconds) {
            m_heaterPowerState = SensorTypes::State::Missing;
            Q_EMIT heaterPowerStateChanged();
        }

        if (!m_lastTemperatureUpdate.isValid() || m_lastTemperatureUpdate.msecsTo(_date) >= oneMinute) {
            m_temperatureState = SensorTypes::State::Missing;
            Q_EMIT temperatureStateChanged();
        }

        if (!m_lastHumidityUpdate.isValid() || m_lastHumidityUpdate.msecsTo(_date) >= oneMinute) {
            m_humidityState = SensorTypes::State::Missing;
            Q_EMIT humidityStateChanged();
        }

        if (!m_lastIndoorTemperatureUpdate.isValid() || m_lastIndoorTemperatureUpdate.msecsTo(_date) >= oneMinute) {
            m_indoorTemperatureState = SensorTypes::State::Missing;
            Q_EMIT indoorTemperatureStateChanged();
        }

        if (!m_lastIndoorHumidityUpdate.isValid() || m_lastIndoorHumidityUpdate.msecsTo(_date) >= oneMinute) {
            m_indoorHumidityState = SensorTypes::State::Missing;
            Q_EMIT indoorHumidityStateChanged();
        }

        if (!m_lastHumidifierUpdate.isValid() || m_lastHumidifierUpdate.msecsTo(_date) >= oneMinute) {
            m_humidifierState = SensorTypes::State::Missing;
            Q_EMIT humidifierStateChanged();
        }
    }
}

/*
 * Allow the light to be controlled directly, either via Home Assistant or directly 
 * to a Bluetooth LE device.
 * 
 * QMetaObject::invokeMethod() is used here because the HA and BLE controllers live
 * in their own thread, so it's necessary to schedule the method call on their own
 * event loop rather than calling them directly.
 */
void Sensors::syncCameraOptions(const QStringList &options, const QString &activeCamera) {
    if (m_home_assistant) {
        QMetaObject::invokeMethod(m_home_assistant, "setCameraOptions", Qt::QueuedConnection,
                                  Q_ARG(QStringList, options), Q_ARG(QString, activeCamera));
    }
}

void Sensors::notifyCameraSelected(const QString &cameraTitle) {
    if (m_home_assistant) {
        QMetaObject::invokeMethod(m_home_assistant, "selectCameraOption", Qt::QueuedConnection,
                                  Q_ARG(QString, cameraTitle));
    }
}

void Sensors::reloadEntityMappings() {
    m_settings.sync();
    m_fan_explicit = !configuredEntity(HAFanEntityKey, "").isEmpty();
    m_has_shell_temp_value = false;
    m_shell_valid = false;
    m_has_shell_temp = false;
    m_house_box_raw_valid = false;
    m_has_house_box = false;
    m_house_box_ts = 0.0;
    m_has_thermal_pos = false;
    Q_EMIT hudTelemetryChanged();
    if (m_home_assistant) {
        QMetaObject::invokeMethod(m_home_assistant, "reapplyCachedStates", Qt::QueuedConnection);
    }
}

bool Sensors::isHaActive() const {
    if (!qEnvironmentVariable("SUPERVISOR_TOKEN").trimmed().isEmpty()) {
        return true;
    }
    return m_settings.value(HAEnabledKey, false).toBool();
}

QString Sensors::configuredEntity(const char *key, const char *defaultEntity) const {
    QString val = m_settings.value(key, QString()).toString().trimmed();
    if (!val.isEmpty()) {
        return val.toLower();
    }
    return QString::fromLatin1(defaultEntity).toLower();
}

void Sensors::toggleLightState(SensorTypes::ControlType controlType, QString id) {
    switch (controlType) {
        case SensorTypes::ControlType::None: {
            break;
        }
        case SensorTypes::ControlType::HomeAssistant: {
            if (m_home_assistant) {
                QMetaObject::invokeMethod(m_home_assistant, [this, id]() { 
                    m_home_assistant->toggleLightState(id);
                }, Qt::QueuedConnection);
            }
            break;
        }
        case SensorTypes::ControlType::BLE: {
            #if defined(USE_BLE_BRIDGE)
            if (m_ble_bridge) {
                QMetaObject::invokeMethod(m_ble_bridge, [this, id]() { 
                    m_ble_bridge->toggleLightState(id);
                }, Qt::QueuedConnection);
            }
            #else
            //qDebug() << "BLE control requested, but module disabled";
            #endif
            break;
        }
    }
}

void Sensors::entitiesChanged(QStringList entities) {
    m_home_assistant_entities = entities;
    Q_EMIT homeAssistantEntitiesChanged(m_home_assistant_entities);
}

void Sensors::bleAddressDiscovered(QString address) {
    if (m_ble_addresses.indexOf(address) < 0) {
        m_ble_addresses.append(address);
    }

    m_ble_addresses.sort();
    Q_EMIT bleAddressesChanged(m_ble_addresses);
}

void Sensors::process(SensorValue sensorValue) {
    bool bleEnabled = m_settings.value(BLEEnabledKey, false).toBool();
    bool haEnabled = isHaActive();

    m_elapsedTimer.start();
    
    m_connectionState = SensorTypes::Connection::Connected;
    Q_EMIT connectionStateChanged();

    const QString idLower = sensorValue.id.toLower();
    bool hudChanged = false;

    if (haEnabled) {
        const QString houseTempEnt = configuredEntity(HAHouseTempEntityKey, "sensor.tortoise_plc_effective_temperature");
        const QString houseHumEnt = configuredEntity(HAHouseHumidityEntityKey, "sensor.tortoise_plc_humidity");
        const QString floorTempEnt = configuredEntity(HAFloorTempEntityKey, "sensor.p1_center_temperature");
        const QString shellTempEnt = configuredEntity(HAShellTempEntityKey, "sensor.tortoise_shell_temperature");
        const QString shellValidEnt = configuredEntity(HAShellValidEntityKey, "binary_sensor.tortoise_shell_valid");
        const QString houseBoxEnt = configuredEntity(HAHouseBoxEntityKey, "sensor.tortoise_house_box");
        const QString thermalPosEnt = configuredEntity(HAThermalPositionEntityKey, "sensor.tortoise_thermal_position");
        const QString thermalCamEnt = configuredEntity(HAThermalCameraInUseEntityKey, "sensor.esp32_p4_dev_kit_thermal_camera_in_use");
        const QString yardTempEnt = configuredEntity(HAYardTempEntityKey, "sensor.back_porch_sensor_temperature");
        const QString yardHumEnt = configuredEntity(HAYardHumidityEntityKey, "sensor.back_porch_sensor_humidity");
        const QString thermostatEnt = configuredEntity(HAThermostatEntityKey, "climate.tortoise_plc_tortoise_thermostat");
        const QString uvEnt = configuredEntity(HAUvSwitchEntityKey, "switch.tortoise_plc_uv_light");
        const QString fanEnt = configuredEntity(HAFanEntityKey, "");
        const QString weatherEnt = configuredEntity(HAWeatherEntityKey, "weather.home");

        if (sensorValue.sensor_type == SensorTypes::SensorType::Temperature && idLower == shellTempEnt) {
            if (sensorValue.temperature.has_value() && std::isfinite(sensorValue.temperature.value())) {
                m_shell_temp = sensorValue.temperature.value();
                m_has_shell_temp_value = true;
            } else {
                m_has_shell_temp_value = false;
            }
            m_has_shell_temp = m_shell_valid && m_has_shell_temp_value && std::isfinite(m_shell_temp);
            hudChanged = true;
        }
        if (sensorValue.temperature.has_value()) {
            const double t = sensorValue.temperature.value();
            if (idLower == houseTempEnt) {
                m_house_temp = t;
                m_has_house_temp = true;
                hudChanged = true;
            }
            if (idLower == floorTempEnt) {
                m_floor_temp = t;
                m_has_floor_temp = true;
                hudChanged = true;
            }
            if (idLower == yardTempEnt) {
                m_yard_temp = t;
                m_has_yard_temp = true;
                hudChanged = true;
            }
        }
        if (sensorValue.humidity.has_value()) {
            const double h = sensorValue.humidity.value();
            if (idLower == houseHumEnt) {
                m_house_humidity = h;
                m_has_house_humidity = true;
                hudChanged = true;
            }
            if (idLower == yardHumEnt) {
                m_yard_humidity = h;
                m_has_yard_humidity = true;
                hudChanged = true;
            }
        }
        if (sensorValue.sensor_type == SensorTypes::SensorType::Climate && idLower == thermostatEnt) {
            if (sensorValue.hvac_action.has_value()) {
                m_thermostat_action = sensorValue.hvac_action.value();
                if (!m_fan_explicit) {
                    m_fan_on = (m_thermostat_action == QStringLiteral("cooling"));
                }
                hudChanged = true;
            }
            if (sensorValue.preset_mode.has_value()) {
                m_thermostat_preset = sensorValue.preset_mode.value();
                hudChanged = true;
            }
            if (sensorValue.target_temp_low.has_value()) {
                m_target_temp_low = sensorValue.target_temp_low.value();
                hudChanged = true;
            }
            if (sensorValue.target_temp_high.has_value()) {
                m_target_temp_high = sensorValue.target_temp_high.value();
                hudChanged = true;
            }
            if (!m_has_house_temp && sensorValue.temperature.has_value()) {
                m_house_temp = sensorValue.temperature.value();
                m_has_house_temp = true;
                hudChanged = true;
            }
        }
        if (sensorValue.state.has_value()) {
            if (idLower == uvEnt) {
                m_uv_on = sensorValue.state.value();
                hudChanged = true;
            }
            if (idLower == QStringLiteral("binary_sensor.tortoise_awake")) {
                const bool nextAwake = sensorValue.state.value();
                const QDateTime wokeDt = parseHaIsoTimestamp(sensorValue.text_value.value_or(QString()));
                if (nextAwake && (!m_has_awake_state ? wokeDt.isValid() : !m_tortoise_awake)) {
                    ensureActivityLogToday();
                    if (m_awake_logged_date != m_activity_date) {
                        m_awake_logged_date = m_activity_date;
                        appendActivityEvent(QStringLiteral("Woke up"), QStringLiteral("day"), wokeDt);
                    }
                }
                m_has_awake_state = true;
                m_tortoise_awake = nextAwake;
            }
            if (idLower == QStringLiteral("binary_sensor.tortoise_asleep")) {
                const bool nextAsleep = sensorValue.state.value();
                const QDateTime asleepDt = parseHaIsoTimestamp(sensorValue.text_value.value_or(QString()));
                if (nextAsleep && (!m_has_asleep_state ? asleepDt.isValid() : !m_tortoise_asleep)) {
                    upsertActivityEvent(QStringLiteral("Went to bed"), QStringLiteral("night"), asleepDt);
                } else if (m_has_asleep_state && !nextAsleep && m_tortoise_asleep) {
                    // False-alarm nap: he got back up, so remove the tentative bedtime entry
                    removeActivityEventByText(QStringLiteral("Went to bed"));
                }
                m_has_asleep_state = true;
                m_tortoise_asleep = nextAsleep;
            }
            if (idLower == shellValidEnt) {
                m_shell_valid = sensorValue.state.value();
                m_has_shell_temp = m_shell_valid && m_has_shell_temp_value && std::isfinite(m_shell_temp);
                hudChanged = true;
            }
            if (!fanEnt.isEmpty() && idLower == fanEnt) {
                m_fan_explicit = true;
                m_fan_on = sensorValue.state.value();
                hudChanged = true;
            }
        }
        if (sensorValue.sensor_type == SensorTypes::SensorType::HouseBox && idLower == houseBoxEnt) {
            const bool valid = sensorValue.box_valid.value_or(false) &&
                               sensorValue.box_cx_pct.has_value() &&
                               sensorValue.box_cy_pct.has_value();
            m_house_box_raw_valid = valid;
            if (valid) {
                m_house_box_cx = sensorValue.box_cx_pct.value();
                m_house_box_cy = sensorValue.box_cy_pct.value();
                m_house_box_x1 = sensorValue.box_x1_pct.value_or(m_house_box_cx);
                m_house_box_y1 = sensorValue.box_y1_pct.value_or(m_house_box_cy);
                m_house_box_x2 = sensorValue.box_x2_pct.value_or(m_house_box_cx);
                m_house_box_y2 = sensorValue.box_y2_pct.value_or(m_house_box_cy);
                m_house_box_w = sensorValue.box_w_pct.value_or(std::max(0.0, m_house_box_x2 - m_house_box_x1));
                m_house_box_h = sensorValue.box_h_pct.value_or(std::max(0.0, m_house_box_y2 - m_house_box_y1));
                m_house_box_score = sensorValue.box_score.value_or(0.0);
                m_house_box_camera = sensorValue.box_camera.value_or(QStringLiteral("tortoise_camera"));
                const double nowSec = QDateTime::currentMSecsSinceEpoch() / 1000.0;
                m_house_box_ts = sensorValue.box_ts.value_or(nowSec);
                m_has_house_box = (nowSec - m_house_box_ts) <= 30.0;
            } else {
                m_has_house_box = false;
            }
            hudChanged = true;
        }
        if (sensorValue.sensor_type == SensorTypes::SensorType::ThermalPosition && idLower == thermalPosEnt) {
            const bool valid = sensorValue.thermal_position_valid.value_or(false) &&
                               sensorValue.thermal_x_pct.has_value() &&
                               sensorValue.thermal_y_pct.has_value();
            m_has_thermal_pos = valid;
            if (valid) {
                m_thermal_pos_x = sensorValue.thermal_x_pct.value();
                m_thermal_pos_y = sensorValue.thermal_y_pct.value();
                m_thermal_score = sensorValue.thermal_score.value_or(0.0);
            }
            hudChanged = true;
        }
        if (sensorValue.sensor_type == SensorTypes::SensorType::TextValue && idLower == thermalCamEnt) {
            m_thermal_camera_in_use = sensorValue.text_value.value_or(QString());
            hudChanged = true;
        }
        if (sensorValue.sensor_type == SensorTypes::SensorType::TextValue &&
            idLower == QStringLiteral("sensor.tortoise_location")) {
            const QString loc = sensorValue.text_value.value_or(QString()).trimmed();
            if (!loc.isEmpty()) {
                const bool isHouse = (loc.compare(QStringLiteral("House"), Qt::CaseInsensitive) == 0);
                const bool isOutside = (loc.compare(QStringLiteral("Out of house"), Qt::CaseInsensitive) == 0 ||
                                        loc.compare(QStringLiteral("Outside walls"), Qt::CaseInsensitive) == 0);
                if (isHouse || isOutside) {
                    const QString bucket = isHouse ? QStringLiteral("house") : QStringLiteral("outside");
                    if (m_last_location_bucket.isEmpty()) {
                        if (m_activity_log.isEmpty()) {
                            appendActivityEvent(isHouse ? QStringLiteral("Hanging out inside")
                                                        : QStringLiteral("Went for a walk"),
                                                isHouse ? QStringLiteral("house") : QStringLiteral("yard"));
                        }
                    } else if (bucket != m_last_location_bucket) {
                        appendActivityEvent(isHouse ? QStringLiteral("Came back inside")
                                                    : QStringLiteral("Went for a walk"),
                                            isHouse ? QStringLiteral("house") : QStringLiteral("yard"));
                    }
                    m_last_location_bucket = bucket;
                    m_tortoise_in_house = isHouse;
                    m_tortoise_in_yard = isOutside;
                    hudChanged = true;
                }
            }
        }
        if (sensorValue.sensor_type == SensorTypes::SensorType::Weather && idLower == weatherEnt) {
            if (sensorValue.weather_condition.has_value()) {
                m_weather_condition = sensorValue.weather_condition.value();
                hudChanged = true;
            }
            if (!m_has_yard_temp && sensorValue.temperature.has_value()) {
                m_yard_temp = sensorValue.temperature.value();
                m_has_yard_temp = true;
                hudChanged = true;
            }
            if (!m_has_yard_humidity && sensorValue.humidity.has_value()) {
                m_yard_humidity = sensorValue.humidity.value();
                m_has_yard_humidity = true;
                hudChanged = true;
            }
        }
        if (hudChanged) {
            Q_EMIT hudTelemetryChanged();
        }
    }

    switch (sensorValue.sensor_type) {
        case SensorTypes::SensorType::None: {
            break;
        }
        case SensorTypes::SensorType::Temperature: {
            if ((bleEnabled && sensorValue.id.toLower() == m_settings.value(BLETemperatureAddressKey, "").toString().toLower()) ||
                (haEnabled && sensorValue.id.toLower() == m_settings.value(HATemperatureEntityKey, "").toString().toLower())) {

                if (sensorValue.temperature) {
                    m_temperature = sensorValue.temperature.value();
                    Q_EMIT temperatureChanged();

                    #if defined(QT_DEBUG)
                    //qDebug(sensors) << "temperature: " << m_temperature;
                    #endif

                    m_lastTemperatureUpdate = sensorValue.last_update;

                    if (!m_lastTemperatureUpdate.isValid()) {
                        m_lastTemperatureUpdate = QDateTime::currentDateTime();
                    }

                    if (m_temperature >= m_temperature_max) {
                        m_temperatureState = SensorTypes::State::High;
                    } else if (m_temperature >= m_temperature_min) {
                        m_temperatureState = SensorTypes::State::Normal;
                    } else {
                        m_temperatureState = SensorTypes::State::Low;
                    }

                    Q_EMIT temperatureStateChanged();
                }
            }
            else if ((bleEnabled && sensorValue.id.toLower() == m_settings.value(BLEIndoorTemperatureAddressKey, "").toString().toLower()) ||
                     (haEnabled && sensorValue.id.toLower() == m_settings.value(HAIndoorTemperatureEntityKey, "").toString().toLower())) {

                if (sensorValue.temperature) {
                    m_indoor_temperature = sensorValue.temperature.value();
                    Q_EMIT indoorTemperatureChanged();

                    #if defined(QT_DEBUG)
                    //qDebug(sensors) << "indoor temperature: " << m_indoor_temperature;
                    #endif

                    m_lastIndoorTemperatureUpdate = sensorValue.last_update;

                    if (!m_lastIndoorTemperatureUpdate.isValid()) {
                        m_lastIndoorTemperatureUpdate = QDateTime::currentDateTime();
                    }

                    if (m_indoor_temperature >= m_indoor_temperature_max) {
                        m_indoorTemperatureState = SensorTypes::State::High;
                    } else if (m_indoor_temperature >= m_indoor_temperature_min) {
                        m_indoorTemperatureState = SensorTypes::State::Normal;
                    } else {
                        m_indoorTemperatureState = SensorTypes::State::Low;
                    }

                    Q_EMIT indoorTemperatureStateChanged();
                }
            }
            

            break;
        }
        case SensorTypes::SensorType::Humidity: {
            if ((bleEnabled && sensorValue.id.toLower() == m_settings.value(BLEHumidityAddressKey, "").toString().toLower()) ||
                (haEnabled && sensorValue.id.toLower() == m_settings.value(HAHumidityEntityKey, "").toString().toLower())) {
                if (sensorValue.humidity) {
                    m_humidity = sensorValue.humidity.value();
                    Q_EMIT humidityChanged();

                    #if defined(QT_DEBUG)
                    //qDebug(sensors) << "humidity: " << m_humidity;
                    #endif

                    m_lastHumidityUpdate = sensorValue.last_update;

                    if (!m_lastHumidityUpdate.isValid()) {
                        m_lastHumidityUpdate = QDateTime::currentDateTime();
                    }

                    if (m_humidity >= m_humidity_max) {
                        m_humidityState = SensorTypes::State::High;
                    } else if (m_humidity >= m_humidity_min) {
                        m_humidityState = SensorTypes::State::Normal;
                    } else {
                        m_humidityState = SensorTypes::State::Low;
                    }

                    Q_EMIT humidityStateChanged();
                }
            }
            else if ((bleEnabled && sensorValue.id.toLower() == m_settings.value(BLEIndoorHumidityAddressKey, "").toString().toLower()) ||
                     (haEnabled && sensorValue.id.toLower() == m_settings.value(HAIndoorHumidityEntityKey, "").toString().toLower())) {
                if (sensorValue.humidity) {
                    m_indoor_humidity = sensorValue.humidity.value();
                    Q_EMIT indoorHumidityChanged();

                    #if defined(QT_DEBUG)
                    //qDebug(sensors) << "indoor humidity: " << m_indoor_humidity;
                    #endif

                    m_lastIndoorHumidityUpdate = sensorValue.last_update;

                    if (!m_lastIndoorHumidityUpdate.isValid()) {
                        m_lastIndoorHumidityUpdate = QDateTime::currentDateTime();
                    }

                    if (m_indoor_humidity >= m_indoor_humidity_max) {
                        m_indoorHumidityState = SensorTypes::State::High;
                    } else if (m_indoor_humidity >= m_indoor_humidity_min) {
                        m_indoorHumidityState = SensorTypes::State::Normal;
                    } else {
                        m_indoorHumidityState = SensorTypes::State::Low;
                    }

                    Q_EMIT indoorHumidityStateChanged();
                }
            }

            break;
        }
        case SensorTypes::SensorType::Power: {
            if ((bleEnabled && sensorValue.id.toLower() == m_settings.value(BLELightPowerAddressKey, "").toString().toLower()) ||
                (haEnabled && sensorValue.id.toLower() == m_settings.value(HALightPowerEntityKey, "").toString().toLower()) ||
                (haEnabled && sensorValue.id.toLower() == m_settings.value(HALightSwitchEntityKey, "").toString().toLower())) {

                if (sensorValue.state) {
                    m_light_switch = sensorValue.state.value();
                    Q_EMIT lightSwitchChanged();

                    #if defined(QT_DEBUG)
                    //qDebug(sensors) << "light switch state: " << m_light_switch;
                    #endif
                }

                if (sensorValue.current_power) {
                    m_light_power = sensorValue.current_power.value();
                    Q_EMIT lightPowerChanged();

                    #if defined(QT_DEBUG)
                    //qDebug(sensors) << "light power level: " << m_light_power;
                    #endif

                    m_lastLightPowerUpdate = sensorValue.last_update;

                    if (!m_lastLightPowerUpdate.isValid()) {
                        m_lastLightPowerUpdate = QDateTime::currentDateTime();
                    }

                    if (m_light_switch == true) {
                        if (m_light_power >= m_light_power_max) {
                            m_lightPowerState = SensorTypes::State::High;
                        } else if (m_light_power >= m_light_power_min) {
                            m_lightPowerState = SensorTypes::State::Normal;
                        } else {
                            m_lightPowerState = SensorTypes::State::Low;
                        }
                    } else {
                        // light not turned on, ignore power
                        m_lightPowerState = SensorTypes::State::Normal;
                    }

                    Q_EMIT lightPowerStateChanged();
                }
            } else if ((bleEnabled && sensorValue.id.toLower() == m_settings.value(BLEHeaterPowerAddressKey, "").toString().toLower()) ||
                       (haEnabled && sensorValue.id.toLower() == m_settings.value(HAHeaterPowerEntityKey, "").toString().toLower()) ||
                       (haEnabled && sensorValue.id.toLower() == m_settings.value(HAHeaterSwitchEntityKey, "").toString().toLower())) {

                if (sensorValue.state) {
                    m_heater_switch = sensorValue.state.value();
                    Q_EMIT heaterSwitchChanged();

                    #if defined(QT_DEBUG)
                    //qDebug(sensors) << "heater switch state: " << m_heater_switch;
                    #endif
                }

                if (sensorValue.current_power) {
                    m_heater_power = sensorValue.current_power.value();
                    Q_EMIT heaterPowerChanged();

                    #if defined(QT_DEBUG)
                    //qDebug(sensors) << "heater power level: " << m_heater_power;
                    #endif

                    m_lastHeaterPowerUpdate = sensorValue.last_update;

                    if (!m_lastHeaterPowerUpdate.isValid()) {
                        m_lastHeaterPowerUpdate = QDateTime::currentDateTime();
                    }

                    if (m_heater_switch == true) {
                        if (m_heater_power >= m_heater_power_max) {
                            m_heaterPowerState = SensorTypes::State::High;
                        } else if (m_heater_power >= m_heater_power_min) {
                            m_heaterPowerState = SensorTypes::State::Normal;
                        } else {
                            m_heaterPowerState = SensorTypes::State::Low;
                        }
                    } else {
                        // heater not turned on, ignore power
                        m_heaterPowerState = SensorTypes::State::Normal;
                    }

                    Q_EMIT heaterPowerStateChanged();
                }
            } else {
                #if defined(QT_DEBUG)
                // disable by default, BLE and HomeAssistant both produce a flood of
                // messages if there are many devices
                //qDebug(sensors) << "device not assigned:" << sensorValue.id;
                #endif
            }
            break;
        }
        case SensorTypes::SensorType::Bot: {
            break;
        }
        case SensorTypes::SensorType::Humidifier: {
            if (haEnabled /*&& sensorValue.id.toLower() == m_settings.value(HAMessageEntityKey, "").toString().toLower()*/) {
                if (sensorValue.state) {
                    if (sensorValue.state.value() == true) {
                        m_humidifierState = SensorTypes::State::Low;
                    }
                    else {
                        m_humidifierState = SensorTypes::State::Normal;
                    }

                    #if defined(QT_DEBUG)
                    //qDebug(sensors) << "humidifier state: " << m_humidifierState;
                    #endif
                }

                m_lastHumidifierUpdate = sensorValue.last_update;

                if (!m_lastHumidifierUpdate.isValid()) {
                    m_lastHumidifierUpdate = QDateTime::currentDateTime();
                }

                Q_EMIT humidifierStateChanged();
            }
            break;
        }
        case SensorTypes::SensorType::TextSelection: {
            if (haEnabled /*&& sensorValue.id.toLower() == m_settings.value(HAMessageEntityKey, "").toString().toLower()*/) {
                if (sensorValue.current_message) {
                    m_current_message = sensorValue.current_message.value();
                    Q_EMIT currentMessageChanged();

                    #if defined(QT_DEBUG)
                    //qDebug(sensors) << "current message: " << m_current_message;
                    #endif
                }

                if (sensorValue.message_options) {
                    m_message_options = sensorValue.message_options.value();
                    Q_EMIT messageOptionsChanged();

                    #if defined(QT_DEBUG)
                    //qDebug(sensors) << "message options: " << m_message_options;
                    #endif
                }

                m_lastMessageUpdate = sensorValue.last_update;

                if (!m_lastMessageUpdate.isValid()) {
                    m_lastMessageUpdate = QDateTime::currentDateTime();
                }

                m_messageState = SensorTypes::State::Normal;

                Q_EMIT messageStateChanged();
            }
            break;
        }
        case SensorTypes::SensorType::CameraSwitcher: {
            if (haEnabled /*&& sensorValue.id.toLower() == m_settings.value(HAMessageEntityKey, "").toString().toLower()*/) {
                if (sensorValue.current_camera) {
                    m_current_camera = sensorValue.current_camera.value();
                    Q_EMIT currentCameraChanged();

                    #if defined(QT_DEBUG)
                    //qDebug(sensors) << "current camera: " << m_current_camera;
                    #endif
                }

                if (sensorValue.camera_options) {
                    m_camera_options = sensorValue.camera_options.value();
                    Q_EMIT cameraOptionsChanged();

                    #if defined(QT_DEBUG)
                    //qDebug(sensors) << "camera options: " << m_camera_options;
                    #endif
                }

                m_lastCameraUpdate = sensorValue.last_update;

                if (!m_lastCameraUpdate.isValid()) {
                    m_lastCameraUpdate = QDateTime::currentDateTime();
                }

                m_cameraState = SensorTypes::State::Normal;

                Q_EMIT cameraStateChanged();
            }
            break;
        }
        default: {
            #if defined(QT_DEBUG)
            // disable by default, BLE and HomeAssistant both produce a flood of
            // messages if there are many devices
            //qDebug(sensors) << "unknown sensor type:" << sensorValue.sensor_type;
            #endif
            break;
        }
    }
}

void Sensors::watchdog() {
    bool bleEnabled = m_settings.value(BLEEnabledKey, false).toBool();
    bool haEnabled = isHaActive();

    if (bleEnabled || haEnabled) {
        if (m_elapsedTimer.elapsed() >= SENSORS_WATCHDOG_TIMEOUT_SEC * 1000) {
            qCritical(sensors) << Q_FUNC_INFO << "no sensor values received within watchdog timeout";
            m_elapsedTimer.start();
            m_connectionState = SensorTypes::Connection::Disconnected;
            Q_EMIT connectionStateChanged();
            if (m_home_assistant) {
                Q_EMIT m_home_assistant->shouldReconnect();
            }
        }
    }
}
