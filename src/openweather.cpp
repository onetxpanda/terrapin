/*

*/
#include <iostream>

#include <QDebug>
#include <QSettings>
#include <QString>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrl>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include "openweather.hpp"

Q_DECLARE_LOGGING_CATEGORY(openweather)
Q_LOGGING_CATEGORY(openweather, "openweather")

OpenWeather::OpenWeather(QQuickItem* parent): QQuickItem{parent} {
    m_networkManager = new QNetworkAccessManager(this);
}

OpenWeather::~OpenWeather() {}

void OpenWeather::run() {
    QSettings qs;
    QString apiKey = qEnvironmentVariable("OPENWEATHER_API_KEY").trimmed();
    if (apiKey.isEmpty()) {
        apiKey = qs.value(QStringLiteral("openweather/apiKey")).toString().trimmed();
    }
    if (apiKey.isEmpty() || apiKey.compare(QStringLiteral("REDACTED"), Qt::CaseInsensitive) == 0) {
        return;
    }

    m_updateTimer.setSingleShot(false);
    m_updateTimer.start(30000);
    QObject::connect(&m_updateTimer, &QTimer::timeout, this, &OpenWeather::update);

    QObject::connect(m_networkManager, &QNetworkAccessManager::finished, this, [this](QNetworkReply* reply) {
        if (reply->error() == QNetworkReply::NoError) {
            int httpStatusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (httpStatusCode >= 200 && httpStatusCode < 300) {
                QString response = reply->readAll();
                process(response);
            } else {
                m_temperatureState = SensorTypes::State::Missing;
                Q_EMIT temperatureStateChanged();
                m_humidityState = SensorTypes::State::Missing;
                Q_EMIT humidityStateChanged();
                qCWarning(openweather) << "HTTP Request failed with status code:" << httpStatusCode;
                QString response = reply->readAll();
                qCWarning(openweather) << "HTTP Response" << response;
            }
        } else {
            m_temperatureState = SensorTypes::State::Missing;
            Q_EMIT temperatureStateChanged();
            m_humidityState = SensorTypes::State::Missing;
            Q_EMIT humidityStateChanged();
            qCWarning(openweather) << "HTTP Request failed:" << reply->errorString();
        }
        reply->deleteLater();
    });

    m_elapsedTimer.start();

    update();
}

void OpenWeather::update() {
    QSettings qs;
    QString apiKey = qEnvironmentVariable("OPENWEATHER_API_KEY").trimmed();
    if (apiKey.isEmpty()) {
        apiKey = qs.value(QStringLiteral("openweather/apiKey")).toString().trimmed();
    }
    if (apiKey.isEmpty() || apiKey.compare(QStringLiteral("REDACTED"), Qt::CaseInsensitive) == 0) {
        return;
    }
    QString zip = qs.value(QStringLiteral("openweather/zip"), QStringLiteral("00000,us")).toString().trimmed();
    QNetworkRequest request(QUrl(QStringLiteral("https://api.openweathermap.org/data/2.5/weather?zip=%1&units=imperial&appid=%2").arg(zip, apiKey)));

    m_networkManager->get(request);
}


void OpenWeather::process(QString response) {
    m_elapsedTimer.start();

    /*
    {
        "coord": {
            "lon": 7.367,
            "lat": 45.133
        },
        "weather": [
            {
                "id": 501,
                "main": "Rain",
                "description": "moderate rain",
                "icon": "10d"
            }
        ],
        "base": "stations",
        "main": {
            "temp": 284.2,
            "feels_like": 282.93,
            "temp_min": 283.06,
            "temp_max": 286.82,
            "pressure": 1021,
            "humidity": 60,
            "sea_level": 1021,
            "grnd_level": 910
        },
        "visibility": 10000,
        "wind": {
            "speed": 4.09,
            "deg": 121,
            "gust": 3.47
        },
        "rain": {
            "1h": 2.73
        },
        "clouds": {
            "all": 83
        },
        "dt": 1726660758,
        "sys": {
            "type": 1,
            "id": 6736,
            "country": "IT",
            "sunrise": 1726636384,
            "sunset": 1726680975
        },
        "timezone": 7200,
        "id": 3165523,
        "name": "Province of Turin",
        "cod": 200
        }
    */

    QJsonDocument jsonResponse = QJsonDocument::fromJson(response.toUtf8());
    if (!jsonResponse.isObject()) {
        qCWarning(openweather) << "Invalid JSON response:" << response;
        m_temperatureState = SensorTypes::State::Missing;
        Q_EMIT temperatureStateChanged();
        m_humidityState = SensorTypes::State::Missing;
        Q_EMIT humidityStateChanged();
        return;
    }

    QJsonObject jsonObject = jsonResponse.object();
    if (jsonObject.contains("main")) {
        QJsonObject mainObject = jsonObject["main"].toObject();
        if (mainObject.contains("temp") && mainObject["temp"].isDouble()) {
            m_temperature = mainObject["temp"].toDouble();
            Q_EMIT temperatureChanged();
            m_temperatureState = SensorTypes::State::Normal;
            Q_EMIT temperatureStateChanged();
        }
        else {
            m_temperatureState = SensorTypes::State::Missing;
            Q_EMIT temperatureStateChanged();
        }

        if (mainObject.contains("humidity") && mainObject["humidity"].isDouble()) {
            m_humidity = mainObject["humidity"].toDouble();
            Q_EMIT humidityChanged();
            m_humidityState = SensorTypes::State::Normal;
            Q_EMIT humidityStateChanged();
        }
        else {
            m_humidityState = SensorTypes::State::Missing;
            Q_EMIT humidityStateChanged();
        }
    } else {
        m_temperatureState = SensorTypes::State::Missing;
        Q_EMIT temperatureStateChanged();
        m_humidityState = SensorTypes::State::Missing;
        Q_EMIT humidityStateChanged();
        qCWarning(openweather) << "JSON response does not contain 'main' object";
    }
}

