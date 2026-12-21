#include <QFile>
#include <QRegularExpression>
#include <QTimer>

#include <unistd.h>
#include <ios>
#include <iostream>
#include <fstream>
#include <string>

#include "platform.hpp"
#include "util.hpp"

Q_DECLARE_LOGGING_CATEGORY(platform)
Q_LOGGING_CATEGORY(platform, "platform")

// Interval between wifi rssi updates, in milliseconds
static const auto wifiRssiTimerInterval = 10000;

Platform::Platform(QQuickItem *parent): QQuickItem{parent} {
    if (isHeadlessMode()) {
        return;
    }
    m_wifiStatusTimer.setSingleShot(false);
    m_wifiStatusTimer.start(wifiRssiTimerInterval);
    QObject::connect(&m_wifiStatusTimer, &QTimer::timeout, this, &Platform::wifiStatus);
}

void Platform::wifiStatus() {
    if (isHeadlessMode()) {
        return;
    }
    QFile file("/proc/net/wireless");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }

    QByteArray _b = file.readAll();
    if (!(_b.length() > 0)) {
        return;
    }

    QRegularExpression re("(?<iface>[\\w-]+):\\s+(?<status>[0-9a-fA-F]{4})\\s+(?<quality>\\d+)\\.?\\s+(?<rssi>-?\\d+)\\.?");

    QRegularExpressionMatch match = re.match(_b);
    if (match.hasMatch()) {
        QString iface = match.captured("iface");
        QString status = match.captured("status");
        QString quality = match.captured("quality");
        QString rssi = match.captured("rssi");

        m_wifiRSSI = rssi.toInt();
        Q_EMIT wifiRSSIChanged();
        
        m_wifiLinkQuality = quality.toInt();
        Q_EMIT wifiLinkQualityChanged();
    }
}

int Platform::getBacklightLevel() {
    return 0;
}

void Platform::setBacklightLevel(int backlightLevel) {
    qDebug() << "Platform::setBacklightLevel(" << backlightLevel << ")";
}
