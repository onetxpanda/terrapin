import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

SettingsPanel {
    comboBoxWidth: 512

    ComboBoxRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Heater"
        model: sensors.bleAddresses
        selectionTarget: bleSettings.heaterAddress

        comboBoxHeight: comboBoxHeight
        comboBoxWidth: comboBoxWidth
    }

    ComboBoxRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Light"
        model: sensors.bleAddresses
        selectionTarget: bleSettings.lightAddress

        comboBoxHeight: comboBoxHeight
        comboBoxWidth: comboBoxWidth
    }

    ComboBoxRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Temperature"
        model: sensors.bleAddresses
        selectionTarget: bleSettings.temperatureAddress

        comboBoxHeight: comboBoxHeight
        comboBoxWidth: comboBoxWidth
    }

    ComboBoxRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Humidity"
        model: sensors.bleAddresses
        selectionTarget: bleSettings.humidityAddress

        comboBoxHeight: comboBoxHeight
        comboBoxWidth: comboBoxWidth
    }
}
