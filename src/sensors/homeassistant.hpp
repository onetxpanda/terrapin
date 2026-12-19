#ifndef HOMEASSISTANT_H
#define HOMEASSISTANT_H

#include <functional>

#include <QObject>
#include <QUuid>
#include <QUrl>
#include <QThread>
#include <QTimer>
#include <QSet>
#include <QHash>
#include <QSettings>
#include <QStringList>
#include <QtWebSockets/QtWebSockets>

#include "sensortypes.hpp"

class QNetworkReply;
class QAuthenticator;

class HomeAssistant : public QObject
{
    Q_OBJECT

public:
    enum class HAConnectionState {
        Disconnected,
        Authentication,
        Connected
    };
    Q_ENUM(HAConnectionState)

    explicit HomeAssistant(QObject *parent = nullptr);
    ~HomeAssistant();

public Q_SLOTS:
    void toggleLightState(QString entity_id);
    void setCameraOptions(QStringList options, QString activeCamera);
    void selectCameraOption(QString cameraTitle);
    void reapplyCachedStates();

    // QtWebsockets
    void onWSConnected();
    void onWSClosed();
    void onWSTextMessageReceived(QString message);

    void onShouldReconnect();

    // avahi
    void discoveredService(QVariantMap txt);

    void setup();

private Q_SLOTS:
    void handleNewStateData(QString entity_id, QVariantMap state, bool deferEntityEmit = false);
    void requestWeatherForecast();
    void watchdog();

Q_SIGNALS:
    void sensorDataReceived(SensorValue sensorValue);
    void weatherForecastReceived(QString cond3h, double temp3h, bool hasTemp3h, bool has3h,
                                 QString cond6h, double temp6h, bool hasTemp6h, bool has6h);
    void entitiesChanged(QStringList entities);
    void cameraSelectRequested(QString cameraTitle);

    void shouldReconnect();

    // internal
    void newStateData(QString entity_id, QVariantMap state);

private:
    Q_DISABLE_COPY(HomeAssistant)

    QTimer* m_watchdog = nullptr;
    QTimer* m_forecast_timer = nullptr;

    QUrl getUrl();
    QString getToken();
    QString cameraSelectEntity();
    bool haEnabled();
    bool mdnsEnabled();
    bool usingSupervisor() const;
    void syncCameraOptionsLocked();
    void rebuildWatchedEntities();
    void requestAllStates(bool initialSync);
    void handleWeatherForecastResponse(const QVariantMap &resultObj);
    bool isNightAt(const QDateTime &dtUtc) const;
    QString adjustWeatherConditionForSun(const QString &cond, const QDateTime &dtUtc) const;
    
    void reconnect();

    void sendCommand(QVariantMap commandData);
    long long sendRequest(QVariantMap commandData, std::function<void(const QVariantMap &)> onResult = nullptr);


    QWebSocket *m_websocket = nullptr;
    //QThread m_websocket_thread;

    long long m_last_ha_request = 0;
    bool m_initial_states_loaded = false;
    bool m_has_sun = false;
    bool m_sun_below_horizon = false;
    QDateTime m_sun_next_rising;
    QDateTime m_sun_next_setting;
    QString m_forecast_entity;
    QSet<QString> m_hourlyWeatherEntities;
    QSet<QString> m_watchedEntities;
    QHash<long long, std::function<void(const QVariantMap &)>> m_pendingRequests;

    HAConnectionState m_ha_connection_state = HAConnectionState::Disconnected;

    QUrl m_internal_url;
    QUrl m_external_url;
    bool m_requires_api_password = true;
    QString m_version;
    QUuid m_uuid;
    QString m_location_name;

    QStringList m_entities;
    QSet<QString> m_entitySet;
    QHash<QString, QVariantMap> m_stateCache;
    QStringList m_cameraOptions;
    QString m_activeCamera;

    QSettings m_settings;
};

#endif // HOMEASSISTANT_H
