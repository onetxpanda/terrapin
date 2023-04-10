#ifndef PLATFORM_H
#define PLATFORM_H

#include <QQmlEngine>
#include <QQuickItem>
#include <QSettings>
#include <QTimer>

class Platform : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(int backlightLevel WRITE setBacklightLevel READ getBacklightLevel NOTIFY backlightLevelChanged)

    Q_PROPERTY(int wifiRSSI MEMBER m_wifiRSSI NOTIFY wifiRSSIChanged)
    Q_PROPERTY(int wifiLinkQuality MEMBER m_wifiLinkQuality NOTIFY wifiLinkQualityChanged)

public:
    explicit Platform(QQuickItem *parent = nullptr);

    ~Platform() {}

    static void declareQML() {
        qmlRegisterType<Platform>("Platform", 1, 0, "Platform");
    }

    void setBacklightLevel(int backlightLevel);
    int getBacklightLevel();


public Q_SLOTS:

    void wifiStatus();

Q_SIGNALS:
    void wifiRSSIChanged();
    void wifiLinkQualityChanged();
    void backlightLevelChanged();

private:
    Q_DISABLE_COPY(Platform)

    QTimer m_wifiStatusTimer;

    int m_wifiRSSI = 0;
    int m_wifiLinkQuality = 0;
};

#endif // PLATFORM_H
