#ifndef RETERMINAL_H
#define RETERMINAL_H

#include <QQmlEngine>
#include <QObject>
#include <QSettings>
#include <QTimer>

#include "platform.hpp"

class ReTerminal : public Platform
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(int backlightLevel WRITE setBacklightLevel READ getBacklightLevel NOTIFY backlightLevelChanged)
    Q_PROPERTY(bool backlightEnabled WRITE setBacklightEnabled READ getBacklightEnabled NOTIFY backlightEnabledChanged)

    Q_PROPERTY(int lux MEMBER m_lux NOTIFY luxChanged)

public:
    explicit ReTerminal(QQuickItem *parent = nullptr);

    ~ReTerminal() {}

    enum class Led {
        StaGreen,
        StaRed,
        Usr,
        Buzzer
    };
    Q_ENUM(Led)

    Q_INVOKABLE void setLed(ReTerminal::Led led, bool state);
    void setBacklightLevel(int backlightLevel);
    Q_INVOKABLE void setBacklightEnabled(bool backlightEnabled);

    Q_INVOKABLE int getLux();

    int getBacklightLevel();
    Q_INVOKABLE bool getBacklightEnabled();

    static void declareQML() {
        qmlRegisterType<ReTerminal>("ReTerminal", 1, 0, "ReTerminal");
    }

Q_SIGNALS:
    void backlightLevelChanged();
    void backlightEnabledChanged();

    void luxChanged();

private Q_SLOTS:

    void updateLightSensor(); 

private:
    Q_DISABLE_COPY(ReTerminal)

    QSettings m_settings;

    QTimer m_lightSensorTimer;

    int m_lux = 0;
};

#endif // RETERMINAL_H
