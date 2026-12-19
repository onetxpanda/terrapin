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
    Q_INVOKABLE void reloadEntityMappings();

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

    // Variant A PLC Corner HUD telemetry
    Q_PROPERTY(double houseTemp MEMBER m_house_temp NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool hasHouseTemp MEMBER m_has_house_temp NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double houseHumidity MEMBER m_house_humidity NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool hasHouseHumidity MEMBER m_has_house_humidity NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double floorTemp MEMBER m_floor_temp NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool hasFloorTemp MEMBER m_has_floor_temp NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double shellTemp MEMBER m_shell_temp NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool hasShellTemp MEMBER m_has_shell_temp NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool shellValid MEMBER m_shell_valid NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool hasHouseBox MEMBER m_has_house_box NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double houseBoxX1 MEMBER m_house_box_x1 NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double houseBoxY1 MEMBER m_house_box_y1 NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double houseBoxX2 MEMBER m_house_box_x2 NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double houseBoxY2 MEMBER m_house_box_y2 NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double houseBoxCx MEMBER m_house_box_cx NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double houseBoxCy MEMBER m_house_box_cy NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double houseBoxW MEMBER m_house_box_w NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double houseBoxH MEMBER m_house_box_h NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double houseBoxScore MEMBER m_house_box_score NOTIFY hudTelemetryChanged)
    Q_PROPERTY(QString houseBoxCamera MEMBER m_house_box_camera NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool hasYardBox MEMBER m_has_yard_box NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double yardBoxX1 MEMBER m_yard_box_x1 NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double yardBoxY1 MEMBER m_yard_box_y1 NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double yardBoxX2 MEMBER m_yard_box_x2 NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double yardBoxY2 MEMBER m_yard_box_y2 NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double yardBoxCx MEMBER m_yard_box_cx NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double yardBoxCy MEMBER m_yard_box_cy NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double yardBoxW MEMBER m_yard_box_w NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double yardBoxH MEMBER m_yard_box_h NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double yardBoxScore MEMBER m_yard_box_score NOTIFY hudTelemetryChanged)
    Q_PROPERTY(QString yardBoxCamera MEMBER m_yard_box_camera NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool hasThermalPosition MEMBER m_has_thermal_pos NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double thermalPosX MEMBER m_thermal_pos_x NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double thermalPosY MEMBER m_thermal_pos_y NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double thermalScore MEMBER m_thermal_score NOTIFY hudTelemetryChanged)
    Q_PROPERTY(QString thermalCameraInUse MEMBER m_thermal_camera_in_use NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double yardTemp MEMBER m_yard_temp NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool hasYardTemp MEMBER m_has_yard_temp NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double yardHumidity MEMBER m_yard_humidity NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool hasYardHumidity MEMBER m_has_yard_humidity NOTIFY hudTelemetryChanged)
    Q_PROPERTY(QString thermostatAction MEMBER m_thermostat_action NOTIFY hudTelemetryChanged)
    Q_PROPERTY(QString thermostatPreset MEMBER m_thermostat_preset NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double targetTempLow MEMBER m_target_temp_low NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double targetTempHigh MEMBER m_target_temp_high NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool uvOn MEMBER m_uv_on NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool fanOn MEMBER m_fan_on NOTIFY hudTelemetryChanged)
    Q_PROPERTY(QString weatherCondition MEMBER m_weather_condition NOTIFY hudTelemetryChanged)
    Q_PROPERTY(QString weatherConditionRaw MEMBER m_weather_condition_raw NOTIFY hudTelemetryChanged)
    Q_PROPERTY(QString forecast3hCondition MEMBER m_forecast_3h_cond NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double forecast3hTemp MEMBER m_forecast_3h_temp NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool hasForecast3hTemp MEMBER m_has_forecast_3h_temp NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool hasForecast3h MEMBER m_has_forecast_3h NOTIFY hudTelemetryChanged)
    Q_PROPERTY(QString forecast6hCondition MEMBER m_forecast_6h_cond NOTIFY hudTelemetryChanged)
    Q_PROPERTY(double forecast6hTemp MEMBER m_forecast_6h_temp NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool hasForecast6hTemp MEMBER m_has_forecast_6h_temp NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool hasForecast6h MEMBER m_has_forecast_6h NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool tortoiseInHouse MEMBER m_tortoise_in_house NOTIFY hudTelemetryChanged)
    Q_PROPERTY(bool tortoiseInYard MEMBER m_tortoise_in_yard NOTIFY hudTelemetryChanged)
    Q_PROPERTY(QVariantList activityLog READ activityLog NOTIFY activityLogChanged)
    Q_PROPERTY(QString activityStatus READ activityStatus NOTIFY activityLogChanged)
    Q_PROPERTY(QVariantList statsSlides READ statsSlides NOTIFY statsSlidesChanged)

    QVariantList activityLog() const { return m_activity_log; }
    QString activityStatus() const { return m_activity_status; }
    QVariantList statsSlides() const { return m_stats_slides; }

private Q_SLOTS:
    void process(SensorValue sensorValue);
    void onWeatherForecastReceived(QString cond3h, double temp3h, bool hasTemp3h, bool has3h,
                                   QString cond6h, double temp6h, bool hasTemp6h, bool has6h);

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

    void currentCameraChanged();
    void cameraOptionsChanged();
    void hudTelemetryChanged();
    void activityLogChanged();
    void statsSlidesChanged();


private:
    Q_DISABLE_COPY(Sensors)

    void stateCheck();
    bool isHaActive() const;
    QString configuredEntity(const char *key, const char *defaultEntity) const;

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

    double m_house_temp = 0.0;
    bool m_has_house_temp = false;
    double m_house_humidity = 0.0;
    bool m_has_house_humidity = false;
    double m_floor_temp = 0.0;
    bool m_has_floor_temp = false;
    double m_shell_temp = 0.0;
    bool m_has_shell_temp_value = false;
    bool m_shell_valid = false;
    bool m_has_shell_temp = false;
    bool m_house_box_raw_valid = false;
    bool m_has_house_box = false;
    double m_house_box_x1 = 0.0;
    double m_house_box_y1 = 0.0;
    double m_house_box_x2 = 0.0;
    double m_house_box_y2 = 0.0;
    double m_house_box_cx = 0.0;
    double m_house_box_cy = 0.0;
    double m_house_box_w = 0.0;
    double m_house_box_h = 0.0;
    double m_house_box_score = 0.0;
    QString m_house_box_camera = QStringLiteral("tortoise_camera");
    double m_house_box_ts = 0.0;
    bool m_yard_box_raw_valid = false;
    bool m_has_yard_box = false;
    double m_yard_box_x1 = 0.0;
    double m_yard_box_y1 = 0.0;
    double m_yard_box_x2 = 0.0;
    double m_yard_box_y2 = 0.0;
    double m_yard_box_cx = 0.0;
    double m_yard_box_cy = 0.0;
    double m_yard_box_w = 0.0;
    double m_yard_box_h = 0.0;
    double m_yard_box_score = 0.0;
    QString m_yard_box_camera = QStringLiteral("yard_camera");
    double m_yard_box_ts = 0.0;
    bool m_has_thermal_pos = false;
    double m_thermal_pos_x = 0.0;
    double m_thermal_pos_y = 0.0;
    double m_thermal_score = 0.0;
    QString m_thermal_camera_in_use;
    double m_yard_temp = 0.0;
    bool m_has_yard_temp = false;
    double m_yard_humidity = 0.0;
    bool m_has_yard_humidity = false;
    QString m_thermostat_action = QStringLiteral("idle");
    QString m_thermostat_preset;
    double m_target_temp_low = 80.0;
    double m_target_temp_high = 85.0;
    bool m_uv_on = false;
    bool m_fan_on = false;
    bool m_fan_explicit = false;
    QString m_weather_condition;
    QString m_weather_condition_raw;
    QString m_forecast_3h_cond;
    double m_forecast_3h_temp = 0.0;
    bool m_has_forecast_3h_temp = false;
    bool m_has_forecast_3h = false;
    QString m_forecast_6h_cond;
    double m_forecast_6h_temp = 0.0;
    bool m_has_forecast_6h_temp = false;
    bool m_has_forecast_6h = false;
    bool m_tortoise_in_house = false;
    bool m_tortoise_in_yard = false;
    QVariantList m_activity_log;
    QString m_activity_status;
    QVariantList m_stats_slides;
};

#endif // SENSORS_H
