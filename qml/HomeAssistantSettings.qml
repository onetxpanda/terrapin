import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

SettingsPanel {
    comboBoxWidth: 720

    ComboBoxRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Heater Power"
        model: sensors.homeAssistantEntities
        selectionTarget: homeAssistantSettings.heaterPowerEntity

        comboBoxHeight: comboBoxHeight
        comboBoxWidth: comboBoxWidth
    }

    ComboBoxRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Heater Switch"
        model: sensors.homeAssistantEntities
        selectionTarget: homeAssistantSettings.heaterSwitchEntity

        comboBoxHeight: comboBoxHeight
        comboBoxWidth: comboBoxWidth
    }

    ComboBoxRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Light Power"
        model: sensors.homeAssistantEntities
        selectionTarget: homeAssistantSettings.lightPowerEntity

        comboBoxHeight: comboBoxHeight
        comboBoxWidth: comboBoxWidth
    }

    ComboBoxRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Light Switch"
        model: sensors.homeAssistantEntities
        selectionTarget: homeAssistantSettings.lightSwitchEntity

        comboBoxHeight: comboBoxHeight
        comboBoxWidth: comboBoxWidth
    }

    ComboBoxRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Temperature"
        model: sensors.homeAssistantEntities
        selectionTarget: homeAssistantSettings.temperatureEntity

        comboBoxHeight: comboBoxHeight
        comboBoxWidth: comboBoxWidth
    }

    ComboBoxRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Humidity"
        model: sensors.homeAssistantEntities
        selectionTarget: homeAssistantSettings.humidityEntity

        comboBoxHeight: comboBoxHeight
        comboBoxWidth: comboBoxWidth
    }
}
