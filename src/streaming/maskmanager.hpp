#ifndef _MASK_MANAGER_H_
#define _MASK_MANAGER_H_

#include <QMap>
#include <QQmlEngine>
#include <QQuickItem>
#include <QSettings>
#include <QString>
#include <QVariantList>
#include <QVector>

struct MaskRect {
    double x = 0.0;
    double y = 0.0;
    double w = 0.0;
    double h = 0.0;
};

struct CameraMaskConfig {
    bool enabled = false;
    bool inverted = false;
    QVector<MaskRect> zones;
};

class MaskManager : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(int revision READ revision NOTIFY masksChanged)

public:
    explicit MaskManager(QQuickItem *parent = nullptr);
    ~MaskManager() override = default;

    static void declareQML() {
        qmlRegisterType<MaskManager>("MaskManager", 1, 0, "MaskManager");
    }

    int revision() const { return m_revision; }

    Q_INVOKABLE bool isEnabled(const QString &cameraKey) const;
    Q_INVOKABLE void setEnabled(const QString &cameraKey, bool enabled);

    Q_INVOKABLE bool isInverted(const QString &cameraKey) const;
    Q_INVOKABLE void setInverted(const QString &cameraKey, bool inverted);

    Q_INVOKABLE QVariantList zones(const QString &cameraKey) const;
    Q_INVOKABLE void setZones(const QString &cameraKey, const QVariantList &zones);

    Q_INVOKABLE QString summary(const QString &cameraKey) const;
    Q_INVOKABLE void resetCamera(const QString &cameraKey);

Q_SIGNALS:
    void masksChanged();

private:
    Q_DISABLE_COPY(MaskManager)

    CameraMaskConfig resolvedConfig(const QString &cameraKey) const;
    static CameraMaskConfig defaultConfigFor(const QString &cameraKey);
    static MaskRect clampRect(double x, double y, double w, double h);
    void load();
    void save();

    QSettings m_settings;
    QMap<QString, CameraMaskConfig> m_configs;
    int m_revision = 0;
};

#endif
