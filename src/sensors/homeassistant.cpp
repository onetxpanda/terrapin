#include <iostream>

#include <QtEndian>
#include <QDebug>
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

void HomeAssistant::toggleLightState(QString entity_id) {
    QVariantMap call_service;
    call_service.insert("id", m_last_ha_request);
    call_service.insert("type", "call_service");
    call_service.insert("domain", "switch");
    call_service.insert("service", "toggle");
    
    QVariantMap target;
    target.insert("entity_id", entity_id);
    
    call_service.insert("target", target);

    sendCommand(call_service);
}

void HomeAssistant::setCameraOptions(QStringList options, QString activeCamera) {
    m_cameraOptions = options;
    m_activeCamera = activeCamera;
    syncCameraOptionsLocked();
}

void HomeAssistant::syncCameraOptionsLocked() {
    if (m_ha_connection_state != HAConnectionState::Connected || m_cameraOptions.isEmpty()) {
        return;
    }
    QString entityId = cameraSelectEntity();
    if (entityId.isEmpty()) {
        return;
    }

    QVariantMap serviceData;
    serviceData.insert("options", m_cameraOptions);
    QVariantMap target;
    target.insert("entity_id", entityId);

    QVariantMap cmd;
    cmd.insert("id", m_last_ha_request);
    cmd.insert("type", "call_service");
    cmd.insert("domain", "input_select");
    cmd.insert("service", "set_options");
    cmd.insert("service_data", serviceData);
    cmd.insert("target", target);
    sendCommand(cmd);

    if (!m_activeCamera.isEmpty() && m_cameraOptions.contains(m_activeCamera)) {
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
    cmd.insert("id", m_last_ha_request);
    cmd.insert("type", "call_service");
    cmd.insert("domain", "input_select");
    cmd.insert("service", "select_option");
    cmd.insert("service_data", serviceData);
    cmd.insert("target", target);
    sendCommand(cmd);
}

void HomeAssistant::handleNewStateData(QString entity_id, QVariantMap state, bool deferEntityEmit) {
    QString camEntity = cameraSelectEntity();
    if (!camEntity.isEmpty() && entity_id == camEntity) {
        QString selected = state.value("state").toString();
        if (!selected.isEmpty() && selected != QStringLiteral("unknown") && selected != QStringLiteral("unavailable")) {
            m_activeCamera = selected;
            Q_EMIT cameraSelectRequested(selected);
        }
    }

    SensorValue sensorValue;

    sensorValue.sensor_type = SensorTypes::SensorType::None;

    sensorValue.id = entity_id;

    bool entitiesUpdated = false;
    if (!entity_id.isEmpty() && !m_entitySet.contains(entity_id)) {
        m_entitySet.insert(entity_id);
        m_entities.append(entity_id);
        entitiesUpdated = true;
    }

    if (state.contains("last_updated")) {
        sensorValue.last_update = state.value("last_updated").toDateTime();
    }

    if (state.contains("attributes")) {
        auto attributes = state.value("attributes").toMap();

        if (attributes.contains("device_class")) {
            auto device_class = attributes.value("device_class").toString();

            if (device_class == "humidity") {
                sensorValue.sensor_type = SensorTypes::SensorType::Humidity;
                if (state.contains("state")) {
                    bool ok = false;
                    double val = state.value("state").toDouble(&ok);
                    if (ok) {
                        sensorValue.humidity = val;
                    }
                }
            } else if (device_class == "temperature") {
                sensorValue.sensor_type = SensorTypes::SensorType::Temperature;
                if (state.contains("state")) {
                    bool ok = false;
                    double val = state.value("state").toDouble(&ok);
                    if (ok) {
                        sensorValue.temperature = val;
                    }
                }
            } else if (device_class == "switch" || device_class == "outlet") { 
                sensorValue.sensor_type = SensorTypes::SensorType::Power;
                if (state.contains("state")) {
                    QString s = state.value("state").toString();
                    if (s == "on" || s == "off") {
                        sensorValue.state = (s == "on");
                    }
                }
            } else if (device_class == "power") { 
                sensorValue.sensor_type = SensorTypes::SensorType::Power;
                if (state.contains("state")) {
                    bool ok = false;
                    double val = state.value("state").toDouble(&ok);
                    if (ok) {
                        sensorValue.current_power = val;
                    }
                }
            } else {
                #if defined(QT_DEBUG)
                //qDebug(homeassistant) << "Unknown device class:" << state;
                #endif
            }

        } else {
            if (sensorValue.id == "input_select.tortoise_camera_view") {
                sensorValue.sensor_type = SensorTypes::SensorType::CameraSwitcher;
                if (state.contains("state")) {
                    sensorValue.current_camera = state.value("state").toString();
                }
                if (attributes.contains("options")) {
                    sensorValue.camera_options = attributes.value("options").toStringList();
                }
            }
            else if (sensorValue.id == "input_select.tortoise_message") {
                sensorValue.sensor_type = SensorTypes::SensorType::TextSelection;
                if (state.contains("state")) {
                    sensorValue.current_message = state.value("state").toString();
                }
                if (attributes.contains("options")) {
                    sensorValue.message_options = attributes.value("options").toStringList();
                }
            }
            else if (sensorValue.id == "input_boolean.tortoise_humidifier_low") {
                sensorValue.sensor_type = SensorTypes::SensorType::Humidifier;
                if (state.contains("state")) {
                    QString s = state.value("state").toString();
                    if (s == "on" || s == "off") {
                        sensorValue.state = (s == "on");
                    }
                }
            }
            else {
                #if defined(QT_DEBUG)
                //qDebug(homeassistant) << "No device class in state:" << state;
                #endif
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
    
    //qDebug(homeassistant) << "HA disconnected";

    QTimer::singleShot(5000, this, &HomeAssistant::reconnect);
}

/* 
 * This is a state machine that handles websocket responses
 * from the Home Assistant instance.
 * 
 * Because websockets are a bidirectional stream rather than a request
 * response pattern, matching commands to responses must be in-band, 
 * which Home Assistant allows for using an "id" field.
 * 
 * todo: store any sent commands and match them with responses,
 * rather than hardcoding the first few id numbers
 */
void HomeAssistant::onWSTextMessageReceived(QString message) {    
    QJsonParseError parseError;

    QJsonDocument jsonResponse = QJsonDocument::fromJson(message.toUtf8(), &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        //qDebug(homeassistant) << "invalid response: " << parseError.errorString();
        return;
    }

    auto m = jsonResponse.toVariant().toMap();

    auto resp_type = m.value("type").toString();
    auto id = m.value("id").toInt();

    switch (m_ha_connection_state) {
        case HAConnectionState::Disconnected: {
            //qDebug() << "State disconnected, authenticating";

            m_last_ha_request = 0;

            if (resp_type == "auth_required") {
                QVariantMap auth;
                auth.insert("type", "auth");

                QString token = getToken();
                if (m_requires_api_password && token.isEmpty()) {
                    qCritical(homeassistant) << "HomeAssistant requires a token, set token in:" << m_settings.fileName();
                    return;
                }

                auth.insert("access_token", token);
                //qDebug() << "Sending auth token";
                sendCommand(auth);

                m_ha_connection_state = HAConnectionState::Authentication;
            }
            break;
        }
        case HAConnectionState::Authentication: {
            if (resp_type == "auth_ok") {
                //qDebug() << "Auth ok";

                QVariantMap subscribe_events;
                subscribe_events.insert("id", m_last_ha_request);
                subscribe_events.insert("type", "subscribe_events");
                subscribe_events.insert("event_type", "state_changed");
                sendCommand(subscribe_events);

                QVariantMap get_states;
                get_states.insert("id", m_last_ha_request);
                get_states.insert("type", "get_states");
                sendCommand(get_states);

                m_ha_connection_state = HAConnectionState::Connected;
                syncCameraOptionsLocked();
                return;
            }
            else if (resp_type == "auth_invalid") {
                auto message = m.value("message").toString();
                qCritical(homeassistant).noquote() << "HomeAssistant auth failed:" << message;
                m_ha_connection_state = HAConnectionState::Disconnected;
                m_websocket->close();
                return;
            }
            else {
                //qDebug() << "Unknown auth message:" << resp_type;
            }
            break;
        }
        case HAConnectionState::Connected: {
            /*
             * Home Assistant uses "result" for responses to commands, while
             * "event" is used for messages that are the result of entity
             * values changing.
             * 
             * Responses to commands (result) also have an "id" field that matches
             * them to the command that was sent. There is a better way to handle
             * these, see documentation on this method for details.
             */
            if (resp_type == "result") {
                switch (id) {
                    case 0: {
                        // response to auth command, if it were to reach this state
                        break;
                    }
                    case 1: {
                        // response to subscribe_events command
                        break;
                    }
                    case 2: {
                        // response to get_states command
                        auto result = m.value("result").toList();
                        const int beforeCount = m_entities.size();
                        for (const auto &item : result) {
                            QVariantMap itemMap = item.toMap();
                            QString entity_id = itemMap.value("entity_id").toString();
                            handleNewStateData(entity_id, itemMap, true);
                        }
                        if (m_entities.size() != beforeCount) {
                            m_entities.sort();
                            qInfo(homeassistant) << "Loaded" << m_entities.size() << "Home Assistant entities";
                            Q_EMIT entitiesChanged(m_entities);
                        }
                        break;
                    }
                    default: {
                        // these are going to be websocket command responses,
                        // which don't need to be logged or processed further
                        // at the moment
                        break;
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
