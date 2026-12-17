#if defined(USE_BLE_BRIDGE)

#include <iostream>

#include "blebridge.hpp"

Q_DECLARE_LOGGING_CATEGORY(blebridge)
Q_LOGGING_CATEGORY(blebridge, "blebridge")

static void cb(const char* address, SensorData sensor_data, void* userdata) {
    auto ctx = static_cast<BLEBridge::CallbackContext*>(userdata);
    if (!ctx || !ctx->alive.load() || !ctx->bridge) {
        return;
    }
    auto ble_bridge = ctx->bridge;
    
    SensorValue sensorValue;
    sensorValue.id = address;

    Q_EMIT ble_bridge->ble_address_discovered(address);

    switch (sensor_data.manufacturer) {
        case DeviceManufacturer::SwitchBot: {
            switch (sensor_data.model.switchbot_device_model) {
                case SwitchBotDeviceModel::Bot: {
                    sensorValue.sensor_type = SensorTypes::SensorType::Bot;
                    sensorValue.battery = sensor_data.device_data.switchbot_bot.battery;
                    sensorValue.state = sensor_data.device_data.switchbot_bot.state;
                    sensorValue.bluetooth_rssi = sensor_data.device_data.switchbot_bot.bluetooth_rssi;

                    Q_EMIT ble_bridge->sensor_data_received(sensorValue);

                    break;
                }
                case SwitchBotDeviceModel::Meter:
                case SwitchBotDeviceModel::MeterPlus: {
                    sensorValue.sensor_type = SensorTypes::SensorType::Temperature;

                    sensorValue.bluetooth_rssi = sensor_data.device_data.switchbot_meter.bluetooth_rssi;
                    sensorValue.battery = sensor_data.device_data.switchbot_meter.battery;
                    sensorValue.temperature = (9.0/5.0) * sensor_data.device_data.switchbot_meter.temperature + 32.0;

                    Q_EMIT ble_bridge->sensor_data_received(sensorValue);

                    sensorValue.sensor_type = SensorTypes::SensorType::Humidity;
                    sensorValue.humidity = sensor_data.device_data.switchbot_meter.humidity;

                    Q_EMIT ble_bridge->sensor_data_received(sensorValue);

                    break;
                }
                case SwitchBotDeviceModel::PlugMiniUS:
                case SwitchBotDeviceModel::PlugMiniJP: {
                    sensorValue.sensor_type = SensorTypes::SensorType::Power;
                    sensorValue.bluetooth_rssi = sensor_data.device_data.switchbot_plug.bluetooth_rssi;
                    sensorValue.wifi_rssi = sensor_data.device_data.switchbot_plug.wifi_rssi;
                    sensorValue.current_power = sensor_data.device_data.switchbot_plug.watts;
                    sensorValue.state = sensor_data.device_data.switchbot_plug.state;
                    sensorValue.overload = sensor_data.device_data.switchbot_plug.overload;

                    Q_EMIT ble_bridge->sensor_data_received(sensorValue);

                    break;
                }
                default: {
                    break;
                }
            }
            break;
        }
        default: {
            break;
        }
    }
}

BLEBridge::BLEBridge(QObject *parent): QObject{parent} {
    qRegisterMetaType<SensorData>();
}

BLEBridge::~BLEBridge() {
    if (m_ctx) {
        m_ctx->alive.store(false);
    }
}

void BLEBridge::toggleLightState(QString address) {}

void BLEBridge::event_loop() {
    m_ctx = std::make_shared<CallbackContext>();
    m_ctx->bridge = this;
    auto ctx = m_ctx;

    std::thread([ctx]() {
        BLEState bleState = {
            cb,
            ctx.get(),
        };
        ble_bridge_run(&bleState);
    }).detach();
}
#endif
