#ifndef OPENWEATHER_H
#define OPENWEATHER_H

#include <QQuickItem>
#include <QDateTime>
#include <QSettings>
#include <QThread>
#include <QTimer>
#include <QVariantMap>
#include <QNetworkAccessManager>

#include "sensors/sensortypes.hpp"

class OpenWeather : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT

public:
    static void declareQML() {
        qmlRegisterType<OpenWeather>("OpenWeather", 1, 0, "OpenWeather");
    }

    explicit OpenWeather(QQuickItem *parent = nullptr);
    ~OpenWeather();

    Q_INVOKABLE void run();

    Q_PROPERTY(int temperature MEMBER m_temperature NOTIFY temperatureChanged)
    Q_PROPERTY(int temperatureMin MEMBER m_temperature_min NOTIFY temperatureMinChanged)
    Q_PROPERTY(int temperatureMax MEMBER m_temperature_max NOTIFY temperatureMaxChanged)

    Q_PROPERTY(int humidity MEMBER m_humidity NOTIFY humidityChanged)
    Q_PROPERTY(int humidityMin MEMBER m_humidity_min NOTIFY humidityMinChanged)
    Q_PROPERTY(int humidityMax MEMBER m_humidity_max NOTIFY humidityMaxChanged)

    Q_PROPERTY(SensorTypes::State temperatureState MEMBER m_temperatureState NOTIFY temperatureStateChanged)
    Q_PROPERTY(SensorTypes::State humidityState MEMBER m_humidityState NOTIFY humidityStateChanged)

private Q_SLOTS:
    void process(QString response);
    void update();

Q_SIGNALS:
    void temperatureChanged();
    void temperatureMinChanged();
    void temperatureMaxChanged();

    void humidityChanged();
    void humidityMinChanged();
    void humidityMaxChanged();

    void temperatureStateChanged();
    void humidityStateChanged();

private:
    Q_DISABLE_COPY(OpenWeather)

    QElapsedTimer m_elapsedTimer;
    QTimer m_updateTimer;

    QSettings m_settings;

    QNetworkAccessManager *m_networkManager;

        int m_temperature = 0;
    int m_temperature_min = 0;
    int m_temperature_max = 0;

    int m_humidity = 0;
    int m_humidity_min = 0;
    int m_humidity_max = 0;

    QDateTime m_lastTemperatureUpdate;
    QDateTime m_lastHumidityUpdate;

    SensorTypes::State m_temperatureState = SensorTypes::State::Unknown;
    SensorTypes::State m_humidityState = SensorTypes::State::Unknown;
};

#endif // OPENWEATHER_H
