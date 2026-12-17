import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

SettingsPanel {
    id: _haPanel
    property string iconFontFamily: ""

    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 12
        rowSpacing: 12

        ToggleTile {
            title: qsTr("Home Assistant")
            subtitle: qsTr("WebSocket telemetry")
            iconGlyph: "\uE2C2"
            iconFontFamily: _haPanel.iconFontFamily
            checked: homeAssistantSettings.enabled

            onToggled: {
                homeAssistantSettings.enabled = value
            }
        }

        ToggleTile {
            title: qsTr("mDNS Discovery")
            subtitle: qsTr("Auto-locate server")
            iconGlyph: "\uE0F2"
            iconFontFamily: _haPanel.iconFontFamily
            checked: homeAssistantSettings.mdns
            enabled: homeAssistantSettings.enabled

            onToggled: {
                homeAssistantSettings.mdns = value
            }
        }
    }

    Text {
        Layout.fillWidth: true
        Layout.topMargin: 8
        text: qsTr("ENTITY MAPPING")
        color: "#7D8B99"
        font.pixelSize: 13
        font.bold: true
        font.letterSpacing: 1.2
    }

    ComboBoxRow {
        title: qsTr("Heater Power")
        model: sensors.homeAssistantEntities
        selectionTargetValue: homeAssistantSettings.heaterPowerEntity
        enabled: homeAssistantSettings.enabled

        onComboBoxValueChanged: {
            homeAssistantSettings.heaterPowerEntity = value
        }
    }

    ComboBoxRow {
        title: qsTr("Heater Switch")
        model: sensors.homeAssistantEntities
        selectionTargetValue: homeAssistantSettings.heaterSwitchEntity
        enabled: homeAssistantSettings.enabled

        onComboBoxValueChanged: {
            homeAssistantSettings.heaterSwitchEntity = value
        }
    }

    ComboBoxRow {
        title: qsTr("Light Power")
        model: sensors.homeAssistantEntities
        selectionTargetValue: homeAssistantSettings.lightPowerEntity
        enabled: homeAssistantSettings.enabled

        onComboBoxValueChanged: {
            homeAssistantSettings.lightPowerEntity = value
        }
    }

    ComboBoxRow {
        title: qsTr("Light Switch")
        model: sensors.homeAssistantEntities
        selectionTargetValue: homeAssistantSettings.lightSwitchEntity
        enabled: homeAssistantSettings.enabled

        onComboBoxValueChanged: {
            homeAssistantSettings.lightSwitchEntity = value
        }
    }

    ComboBoxRow {
        title: qsTr("Temperature")
        model: sensors.homeAssistantEntities
        selectionTargetValue: homeAssistantSettings.temperatureEntity
        enabled: homeAssistantSettings.enabled

        onComboBoxValueChanged: {
            homeAssistantSettings.temperatureEntity = value
        }
    }

    ComboBoxRow {
        title: qsTr("Humidity")
        model: sensors.homeAssistantEntities
        selectionTargetValue: homeAssistantSettings.humidityEntity
        enabled: homeAssistantSettings.enabled

        onComboBoxValueChanged: {
            homeAssistantSettings.humidityEntity = value
        }
    }

    ComboBoxRow {
        title: qsTr("Indoor Temperature")
        model: sensors.homeAssistantEntities
        selectionTargetValue: homeAssistantSettings.indoorTemperatureEntity
        enabled: homeAssistantSettings.enabled

        onComboBoxValueChanged: {
            homeAssistantSettings.indoorTemperatureEntity = value
        }
    }

    ComboBoxRow {
        title: qsTr("Indoor Humidity")
        model: sensors.homeAssistantEntities
        selectionTargetValue: homeAssistantSettings.indoorHumidityEntity
        enabled: homeAssistantSettings.enabled

        onComboBoxValueChanged: {
            homeAssistantSettings.indoorHumidityEntity = value
        }
    }

    ComboBoxRow {
        title: qsTr("Message")
        model: sensors.homeAssistantEntities
        selectionTargetValue: homeAssistantSettings.messageEntity
        enabled: homeAssistantSettings.enabled

        onComboBoxValueChanged: {
            homeAssistantSettings.messageEntity = value
        }
    }
}
