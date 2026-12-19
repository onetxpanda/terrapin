#ifndef SENSORTYPES_H
#define SENSORTYPES_H

#include <QObject>
#include <QQmlEngine>
#include <QDateTime>
#include <QList>
#include <QString>

#include <optional>

class SensorTypes: public QObject {
    Q_OBJECT

public:
    enum class ControlType {
        None,
        HomeAssistant,
        BLE
    };
    Q_ENUM(ControlType)

    enum class SensorType {
        None,
        Temperature,
        Humidity,
        Humidifier,
        Power,
        Bot,
        ThermalImage,
        TextSelection,
        CameraSwitcher,
        Climate,
        Weather,
        HouseBox,
        ThermalPosition,
        TextValue,
        ActivityLog,
        StatsSlides
    };
    Q_ENUM(SensorType)

    enum class State {
        Unknown,
        Missing,
        Normal,
        Low,
        High
    };
    Q_ENUM(State)

    enum class Connection {
        Unknown,
        Disconnected,
        Connected,
    };
    Q_ENUM(Connection)

    static void declareQML() {
        qmlRegisterType<SensorTypes>("SensorTypes", 1, 0, "SensorTypes");
        qRegisterMetaType<ControlType>();
        qRegisterMetaType<SensorType>();
        qRegisterMetaType<State>();
        qRegisterMetaType<Connection>();
    }
};

struct SensorValue {
public:
    SensorTypes::SensorType sensor_type;
    QString id;
    QDateTime last_update;
    std::optional<int> bluetooth_rssi;
    std::optional<int> wifi_rssi;
    std::optional<int> battery;
    std::optional<bool> state;
    std::optional<bool> overload;
    std::optional<double> temperature;
    std::optional<double> humidity;
    std::optional<double> current_power;
    std::optional<QString> current_message;
    std::optional<QList<QString> > message_options;
    std::optional<QString> current_camera;
    std::optional<QList<QString> > camera_options;
    std::optional<QString> hvac_action;
    std::optional<QString> preset_mode;
    std::optional<double> target_temp_low;
    std::optional<double> target_temp_high;
    std::optional<QString> weather_condition;
    std::optional<QString> weather_condition_raw;
    std::optional<bool> thermal_position_valid;
    std::optional<double> thermal_x_pct;
    std::optional<double> thermal_y_pct;
    std::optional<double> thermal_score;
    std::optional<bool> box_valid;
    std::optional<double> box_x1_pct;
    std::optional<double> box_y1_pct;
    std::optional<double> box_x2_pct;
    std::optional<double> box_y2_pct;
    std::optional<double> box_cx_pct;
    std::optional<double> box_cy_pct;
    std::optional<double> box_w_pct;
    std::optional<double> box_h_pct;
    std::optional<double> box_score;
    std::optional<QString> box_camera;
    std::optional<double> box_ts;
    std::optional<QString> text_value;
    std::optional<QVariantList> activity_events;
    std::optional<QString> activity_status;
    std::optional<QVariantList> stats_slides;
};

Q_DECLARE_METATYPE(SensorValue)

#endif // SENSORTYPES_H
