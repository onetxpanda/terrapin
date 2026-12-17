import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

SettingsPanel {
    id: _alertsPanel
    property string iconFontFamily: ""

    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 12
        rowSpacing: 12

        ToggleTile {
            title: qsTr("Safety Alerts")
            subtitle: qsTr("Enable habitat monitoring")
            iconGlyph: "\uE5E8"
            iconFontFamily: _alertsPanel.iconFontFamily
            checked: settings.notificationsEnabled

            onToggled: {
                settings.notificationsEnabled = value
            }
        }

        ToggleTile {
            title: qsTr("Safety Buzzer")
            subtitle: qsTr("Audible alarm on fault")
            iconGlyph: "\uE44A"
            iconFontFamily: _alertsPanel.iconFontFamily
            checked: settings.buzzerEnabled
            enabled: settings.notificationsEnabled

            onToggled: {
                settings.buzzerEnabled = value
            }
        }
    }

    Text {
        Layout.fillWidth: true
        Layout.topMargin: 8
        text: qsTr("HABITAT THRESHOLDS")
        color: "#7D8B99"
        font.pixelSize: 13
        font.bold: true
        font.letterSpacing: 1.2
    }

    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 12
        rowSpacing: 12

        SliderRow {
            title: qsTr("Temp Min")
            min: 40
            max: 110
            stepSize: 1
            unit: "\u00B0F"
            sliderTargetValue: settings.temperatureMin
            enabled: settings.notificationsEnabled

            onSliderValueChanged: {
                settings.temperatureMin = value
            }
        }

        SliderRow {
            title: qsTr("Temp Max")
            min: 40
            max: 110
            stepSize: 1
            unit: "\u00B0F"
            sliderTargetValue: settings.temperatureMax
            enabled: settings.notificationsEnabled

            onSliderValueChanged: {
                settings.temperatureMax = value
            }
        }

        SliderRow {
            title: qsTr("Humidity Min")
            min: 10
            max: 100
            stepSize: 1
            unit: "%"
            sliderTargetValue: settings.humidityMin
            enabled: settings.notificationsEnabled

            onSliderValueChanged: {
                settings.humidityMin = value
            }
        }

        SliderRow {
            title: qsTr("Humidity Max")
            min: 10
            max: 100
            stepSize: 1
            unit: "%"
            sliderTargetValue: settings.humidityMax
            enabled: settings.notificationsEnabled

            onSliderValueChanged: {
                settings.humidityMax = value
            }
        }

        SliderRow {
            title: qsTr("Heater Min")
            min: 0
            max: 300
            stepSize: 5
            unit: "W"
            sliderTargetValue: settings.heaterPowerMin
            enabled: settings.notificationsEnabled

            onSliderValueChanged: {
                settings.heaterPowerMin = value
            }
        }

        SliderRow {
            title: qsTr("Heater Max")
            min: 0
            max: 300
            stepSize: 5
            unit: "W"
            sliderTargetValue: settings.heaterPowerMax
            enabled: settings.notificationsEnabled

            onSliderValueChanged: {
                settings.heaterPowerMax = value
            }
        }

        SliderRow {
            title: qsTr("Light Min")
            min: 0
            max: 200
            stepSize: 5
            unit: "W"
            sliderTargetValue: settings.lightPowerMin
            enabled: settings.notificationsEnabled

            onSliderValueChanged: {
                settings.lightPowerMin = value
            }
        }

        SliderRow {
            title: qsTr("Light Max")
            min: 0
            max: 200
            stepSize: 5
            unit: "W"
            sliderTargetValue: settings.lightPowerMax
            enabled: settings.notificationsEnabled

            onSliderValueChanged: {
                settings.lightPowerMax = value
            }
        }
    }
}
