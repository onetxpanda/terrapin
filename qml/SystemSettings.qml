import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

import ReTerminal 1.0

SettingsPanel {
    comboBoxWidth: 480
    
    TextRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter
        title: "WiFi RSSI"
        value: reTerminal.wifiRSSI
    }

    SliderRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Backlight"
        sliderTargetValue: reTerminal.backlightLevel

        onSliderValueChanged: {
            reTerminal.backlightLevel = value
        }

        min: 1
        max: 255
    }

    SwitchRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Enable Safety Notifications"
        switchTargetValue: settings.notificationsEnabled

        onSwitchValueChanged: {
            settings.notificationsEnabled = value
        }
    }

    SwitchRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Enable Safety Buzzer"
        switchTargetValue: settings.buzzerEnabled
        enabled: settings.notificationsEnabled

        onSwitchValueChanged: {
            settings.buzzerEnabled = value
        }
    }

    SwitchRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Show Time Overlay"
        switchTargetValue: settings.showTimeOverlay

        onSwitchValueChanged: {
            settings.showTimeOverlay = value
        }
    }

    SwitchRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Show Environmental Overlay"
        switchTargetValue: settings.showEnvironmentalOverlay

        onSwitchValueChanged: {
            settings.showEnvironmentalOverlay = value
        }
    }
}
 