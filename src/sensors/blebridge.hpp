#if defined(USE_BLE_BRIDGE)

#ifndef BLEBRIDGE_H
#define BLEBRIDGE_H

#include <QObject>
#include <QVariantMap>
#include <QThread>

#include "ble_bridge.h"

#include "sensortypes.hpp"

Q_DECLARE_METATYPE(SensorData)

class BLEBridge : public QObject
{
    Q_OBJECT
public:
    explicit BLEBridge(QObject *parent = nullptr);
    ~BLEBridge();

public Q_SLOTS:
    void toggleLightState(QString address);

private Q_SLOTS:
    void event_loop();

Q_SIGNALS:
    void sensor_data_received(SensorValue sensorValue);
    void ble_address_discovered(QString address);

private:
    Q_DISABLE_COPY(BLEBridge)

    friend class Sensors;
};

#endif // BLEBRIDGE_H

#endif // USE_BLE_BRIDGE
