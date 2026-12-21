#include <QFile>
#include <QRegularExpression>
#include <QTimer>

#include <unistd.h>
#include <ios>
#include <iostream>
#include <fstream>
#include <string>

#include "reterminal.hpp"
#include "util.hpp"

Q_DECLARE_LOGGING_CATEGORY(reterminal)
Q_LOGGING_CATEGORY(reterminal, "reterminal")

#define DEFAULT_BACKLIGHT_LEVEL 20
#define DEFAULT_BACKLIGHT_ENABLED true

static const auto backlightLevelKey = QStringLiteral("backlightLevel");
static const auto backlightEnabledKey = QStringLiteral("backlightEnabled");

static const auto backlightDeviceKey = QStringLiteral("/sys/devices/platform/soc/fe804000.i2c/i2c-1/1-0045/backlight/1-0045/brightness");
static const auto luxSensorKey = QStringLiteral("/sys/bus/iio/devices/iio:device0/in_illuminance_input");

static const auto staGreenLEDPath = QStringLiteral("/sys/class/leds/usr_led2/brightness");
static const auto staRedLEDPath = QStringLiteral("/sys/class/leds/usr_led1/brightness");
static const auto usrLEDPath = QStringLiteral("/sys/class/leds/usr_led0/brightness");
static const auto buzzerPath = QStringLiteral("/sys/class/leds/usr_buzzer/brightness");

// Interval between checking the lux sensor in milliseconds
static const auto luxTimerInterval = 2000;

ReTerminal::ReTerminal(QQuickItem *parent): Platform{parent} {
    if (isHeadlessMode()) {
        return;
    }

    // restore the saved value and configure the backlight 
    int _backlightEnabled = getBacklightEnabled();
    setBacklightEnabled(_backlightEnabled);

    // Reset all leds and the buzzer to a consistent state
    setLed(ReTerminal::Led::StaGreen, false);
    setLed(ReTerminal::Led::StaRed, false);
    setLed(ReTerminal::Led::Usr, false);
    setLed(ReTerminal::Led::Buzzer, false);

    m_lightSensorTimer.setSingleShot(false);
    m_lightSensorTimer.start(luxTimerInterval);
    QObject::connect(&m_lightSensorTimer, &QTimer::timeout, this, &ReTerminal::updateLightSensor);
}

void ReTerminal::setLed(ReTerminal::Led led, bool state) {
    if (isHeadlessMode()) {
        return;
    }
    QString filePath;
    switch (led) {
    case ReTerminal::Led::StaGreen:
        filePath = staGreenLEDPath;
        break;
    case ReTerminal::Led::StaRed:
        filePath = staRedLEDPath;
        break;
    case ReTerminal::Led::Usr:
        filePath = usrLEDPath;
        break;
    case ReTerminal::Led::Buzzer:
        filePath = buzzerPath;
        break;
    default:
        qWarning(reterminal) << "Invalid LED specified";
        return;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return;

    QTextStream out(&file);
    out << (state ? 1 : 0);
}

void ReTerminal::updateLightSensor() {
    m_lux = getLux();
    Q_EMIT luxChanged();
}

int ReTerminal::getLux() {
    if (isHeadlessMode()) {
        return 0;
    }
    QFile file(luxSensorKey);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return 0;

    QTextStream in(&file);
    QString contents = in.readAll();
    int luminance = contents.toInt();

    return luminance;
}

int ReTerminal::getBacklightLevel() {
    int level = m_settings.value(backlightLevelKey, DEFAULT_BACKLIGHT_LEVEL).toInt();
    return level > 0 ? level : DEFAULT_BACKLIGHT_LEVEL;
}

void ReTerminal::setBacklightLevel(int backlightLevel) {
    if (isHeadlessMode()) {
        return;
    }
    if (backlightLevel > 0) {
        m_settings.setValue(backlightLevelKey, backlightLevel);
        m_settings.setValue(backlightEnabledKey, true);
        Q_EMIT backlightEnabledChanged();
    } else {
        m_settings.setValue(backlightEnabledKey, false);
        Q_EMIT backlightEnabledChanged();
    }

    QFile file(backlightDeviceKey);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&file);
        out << backlightLevel;
    }

    Q_EMIT backlightLevelChanged();
}

bool ReTerminal::getBacklightEnabled() {
    return m_settings.value(backlightEnabledKey, DEFAULT_BACKLIGHT_ENABLED).toBool();
}

void ReTerminal::setBacklightEnabled(bool backlightEnabled) {
    if (isHeadlessMode()) {
        return;
    }
    m_settings.setValue(backlightEnabledKey, backlightEnabled);

    QFile file(backlightDeviceKey);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&file);

        if (backlightEnabled) {
            int _backlightLevel = getBacklightLevel();
            out << _backlightLevel;
        } else {
            out << 0;
        }
    }

    Q_EMIT backlightEnabledChanged();
}
