#ifndef SENSORS_H
#define SENSORS_H

#include <QQuickItem>
#include <QDateTime>
#include <QSettings>
#include <QThread>
#include <QTimer>
#include <QVariantMap>

#include "sensortypes.hpp"

#if defined(USE_BLE_BRIDGE)
#include "blebridge.hpp"
#endif

#include "homeassistant.hpp"

#include "avahi.hpp"

#define SENSORS_WATCHDOG_TIMEOUT_SEC 30

class Sensors : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT

public:
    static void declareQML() {
        qmlRegisterType<Sensors>("Sensors", 1, 0, "Sensors");
        qRegisterMetaType<SensorValue>();
    }

    explicit Sensors(QQuickItem *parent = nullptr);
    ~Sensors();

    Q_INVOKABLE void run();

    Q_INVOKABLE void toggleLightState(SensorTypes::ControlType controlType, QString id);
    Q_INVOKABLE void syncCameraOptions(const QStringList &options, const QString &activeCamera);
    Q_INVOKABLE void notifyCameraSelected(const QString &cameraTitle);

    Q_PROPERTY(QStringList homeAssistantEntities MEMBER m_home_assistant_entities NOTIFY homeAssistantEntitiesChanged)
    Q_PROPERTY(QStringList bleAddresses MEMBER m_ble_addresses NOTIFY bleAddressesChanged)

    Q_PROPERTY(int temperature MEMBER m_temperature NOTIFY temperatureChanged)
    Q_PROPERTY(int temperatureMin MEMBER m_temperature_min NOTIFY temperatureMinChanged)
    Q_PROPERTY(int temperatureMax MEMBER m_temperature_max NOTIFY temperatureMaxChanged)

    Q_PROPERTY(int humidity MEMBER m_humidity NOTIFY humidityChanged)
    Q_PROPERTY(int humidityMin MEMBER m_humidity_min NOTIFY humidityMinChanged)
    Q_PROPERTY(int humidityMax MEMBER m_humidity_max NOTIFY humidityMaxChanged)

    Q_PROPERTY(int indoorTemperature MEMBER m_indoor_temperature NOTIFY indoorTemperatureChanged)
    Q_PROPERTY(int indoorTemperatureMin MEMBER m_indoor_temperature_min NOTIFY indoorTemperatureMinChanged)
    Q_PROPERTY(int indoorTemperatureMax MEMBER m_indoor_temperature_max NOTIFY indoorTemperatureMaxChanged)

    Q_PROPERTY(int indoorHumidity MEMBER m_indoor_humidity NOTIFY indoorHumidityChanged)
    Q_PROPERTY(int indoorHumidityMin MEMBER m_indoor_humidity_min NOTIFY indoorHumidityMinChanged)
    Q_PROPERTY(int indoorHumidityMax MEMBER m_indoor_humidity_max NOTIFY indoorHumidityMaxChanged)

    Q_PROPERTY(bool lightSwitch MEMBER m_light_switch NOTIFY lightSwitchChanged)
    Q_PROPERTY(int lightPower MEMBER m_light_power NOTIFY lightPowerChanged)
    Q_PROPERTY(int lightPowerMin MEMBER m_light_power_min NOTIFY lightPowerMinChanged)
    Q_PROPERTY(int lightPowerMax MEMBER m_light_power_max NOTIFY lightPowerMaxChanged)

    Q_PROPERTY(bool heaterSwitch MEMBER m_heater_switch NOTIFY heaterSwitchChanged)
    Q_PROPERTY(int heaterPower MEMBER m_heater_power NOTIFY heaterPowerChanged)
    Q_PROPERTY(int heaterPowerMin MEMBER m_heater_power_min NOTIFY heaterPowerMinChanged)
    Q_PROPERTY(int heaterPowerMax MEMBER m_heater_power_max NOTIFY heaterPowerMaxChanged)

    Q_PROPERTY(QString currentMessage MEMBER m_current_message NOTIFY currentMessageChanged)
    Q_PROPERTY(QStringList messageOptions MEMBER m_message_options NOTIFY messageOptionsChanged)

    Q_PROPERTY(QString currentCamera MEMBER m_current_camera NOTIFY currentCameraChanged)
    Q_PROPERTY(QStringList cameraOptions MEMBER m_camera_options NOTIFY cameraOptionsChanged)

    Q_PROPERTY(SensorTypes::Connection connectionState MEMBER m_connectionState NOTIFY connectionStateChanged)

    Q_PROPERTY(SensorTypes::State heaterPowerState MEMBER m_heaterPowerState NOTIFY heaterPowerStateChanged)
    Q_PROPERTY(SensorTypes::State lightPowerState MEMBER m_lightPowerState NOTIFY lightPowerStateChanged)
    Q_PROPERTY(SensorTypes::State temperatureState MEMBER m_temperatureState NOTIFY temperatureStateChanged)
    Q_PROPERTY(SensorTypes::State humidityState MEMBER m_humidityState NOTIFY humidityStateChanged)
    Q_PROPERTY(SensorTypes::State indoorTemperatureState MEMBER m_indoorTemperatureState NOTIFY indoorTemperatureStateChanged)
    Q_PROPERTY(SensorTypes::State indoorHumidityState MEMBER m_indoorHumidityState NOTIFY indoorHumidityStateChanged)
    Q_PROPERTY(SensorTypes::State messageState MEMBER m_messageState NOTIFY messageStateChanged)
    Q_PROPERTY(SensorTypes::State humidifierState MEMBER m_humidifierState NOTIFY humidifierStateChanged)

private Q_SLOTS:
    void process(SensorValue sensorValue);

    void bleAddressDiscovered(QString address);

    void entitiesChanged(QStringList entities);

    void watchdog();

Q_SIGNALS:
    void homeAssistantEntitiesChanged(QStringList entities);
    void bleAddressesChanged(QStringList addresses);
    void cameraSelectRequested(QString cameraTitle);

    void temperatureChanged();
    void temperatureMinChanged();
    void temperatureMaxChanged();

    void humidityChanged();
    void humidityMinChanged();
    void humidityMaxChanged();

    void indoorTemperatureChanged();
    void indoorTemperatureMinChanged();
    void indoorTemperatureMaxChanged();

    void indoorHumidityChanged();
    void indoorHumidityMinChanged();
    void indoorHumidityMaxChanged();

    void lightSwitchChanged();
    void lightPowerChanged();
    void lightPowerMinChanged();
    void lightPowerMaxChanged();

    void heaterSwitchChanged();
    void heaterPowerChanged();
    void heaterPowerMinChanged();
    void heaterPowerMaxChanged();

    void connectionStateChanged();

    void heaterPowerStateChanged();
    void lightPowerStateChanged();
    void temperatureStateChanged();
    void humidityStateChanged();
    void indoorTemperatureStateChanged();
    void indoorHumidityStateChanged();
    void messageStateChanged();
    void humidifierStateChanged();
    void cameraStateChanged();

    void currentMessageChanged();
    void messageOptionsChanged();

    void currentCameraChanged();
    void cameraOptionsChanged();


private:
    Q_DISABLE_COPY(Sensors)

    void stateCheck();

    QElapsedTimer m_elapsedTimer;

    QTimer m_watchdog;

    QSettings m_settings;

    QDateTime m_boot_time;
    QTimer m_state_check_timer;

#if defined(USE_BLE_BRIDGE)
    BLEBridge *m_ble_bridge = nullptr;
    QThread m_ble_bridge_thread;
#endif

    HomeAssistant *m_home_assistant = nullptr;
    QThread m_home_assistant_thread;

    Avahi *m_avahi = nullptr;
    QThread m_avahi_thread;

    QStringList m_home_assistant_entities;
    QStringList m_ble_addresses;

    int m_temperature = 0;
    int m_temperature_min = 0;
    int m_temperature_max = 0;

    int m_humidity = 0;
    int m_humidity_min = 0;
    int m_humidity_max = 0;

    int m_indoor_temperature = 0;
    int m_indoor_temperature_min = 0;
    int m_indoor_temperature_max = 0;

    int m_indoor_humidity = 0;
    int m_indoor_humidity_min = 0;
    int m_indoor_humidity_max = 0;

    bool m_light_switch = false;
    int m_light_power = 0;
    int m_light_power_min = 0;
    int m_light_power_max = 0;

    bool m_heater_switch = false;
    int m_heater_power = 0;
    int m_heater_power_min = 0;
    int m_heater_power_max = 0;

    QString m_current_camera;
    QStringList m_camera_options;

    QString m_current_message;
    QStringList m_message_options;

    QDateTime m_lastHeaterPowerUpdate;
    QDateTime m_lastLightPowerUpdate;
    QDateTime m_lastTemperatureUpdate;
    QDateTime m_lastHumidityUpdate;
    QDateTime m_lastIndoorTemperatureUpdate;
    QDateTime m_lastIndoorHumidityUpdate;
    QDateTime m_lastMessageUpdate;
    QDateTime m_lastHumidifierUpdate;
    QDateTime m_lastCameraUpdate;

    SensorTypes::Connection m_connectionState = SensorTypes::Connection::Unknown;

    SensorTypes::State m_heaterPowerState = SensorTypes::State::Unknown;
    SensorTypes::State m_lightPowerState = SensorTypes::State::Unknown;
    SensorTypes::State m_temperatureState = SensorTypes::State::Unknown;
    SensorTypes::State m_humidityState = SensorTypes::State::Unknown;
    SensorTypes::State m_indoorTemperatureState = SensorTypes::State::Unknown;
    SensorTypes::State m_indoorHumidityState = SensorTypes::State::Unknown;
    SensorTypes::State m_messageState = SensorTypes::State::Unknown;
    SensorTypes::State m_humidifierState = SensorTypes::State::Unknown;
    SensorTypes::State m_cameraState = SensorTypes::State::Unknown;
};

#endif // SENSORS_H
