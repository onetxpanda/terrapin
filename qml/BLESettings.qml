import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

SettingsPanel {
    id: _blePanel
    property string iconFontFamily: ""

    ToggleTile {
        title: qsTr("Bluetooth LE")
        subtitle: qsTr("Direct SwitchBot polling")
        iconGlyph: "\uE0DA"
        iconFontFamily: _blePanel.iconFontFamily
        checked: bleSettings.enabled

        onToggled: {
            bleSettings.enabled = value
        }
    }

    Text {
        Layout.fillWidth: true
        Layout.topMargin: 8
        text: qsTr("DEVICE ADDRESSES")
        color: "#7D8B99"
        font.pixelSize: 13
        font.bold: true
        font.letterSpacing: 1.2
    }

    ComboBoxRow {
        title: qsTr("Heater")
        model: sensors.bleAddresses
        selectionTargetValue: bleSettings.heaterAddress
        enabled: bleSettings.enabled

        onComboBoxValueChanged: {
            bleSettings.heaterAddress = value
        }
    }

    ComboBoxRow {
        title: qsTr("Light")
        model: sensors.bleAddresses
        selectionTargetValue: bleSettings.lightAddress
        enabled: bleSettings.enabled

        onComboBoxValueChanged: {
            bleSettings.lightAddress = value
        }
    }

    ComboBoxRow {
        title: qsTr("Temperature")
        model: sensors.bleAddresses
        selectionTargetValue: bleSettings.temperatureAddress
        enabled: bleSettings.enabled

        onComboBoxValueChanged: {
            bleSettings.temperatureAddress = value
        }
    }

    ComboBoxRow {
        title: qsTr("Humidity")
        model: sensors.bleAddresses
        selectionTargetValue: bleSettings.humidityAddress
        enabled: bleSettings.enabled

        onComboBoxValueChanged: {
            bleSettings.humidityAddress = value
        }
    }

    ComboBoxRow {
        title: qsTr("Indoor Temperature")
        model: sensors.bleAddresses
        selectionTargetValue: bleSettings.indoorTemperatureAddress
        enabled: bleSettings.enabled

        onComboBoxValueChanged: {
            bleSettings.indoorTemperatureAddress = value
        }
    }

    ComboBoxRow {
        title: qsTr("Indoor Humidity")
        model: sensors.bleAddresses
        selectionTargetValue: bleSettings.indoorHumidityAddress
        enabled: bleSettings.enabled

        onComboBoxValueChanged: {
            bleSettings.indoorHumidityAddress = value
        }
    }
}
