import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

SettingsPanel {
    comboBoxWidth: 240

    ComboBoxRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Framerate"
        model: ["0", "24", "30", "48", "60"]
        selectionTargetValue: cameraItem.framerate
        onComboBoxValueChanged: {
            cameraItem.framerate = parseInt(value)
        }

        //comboBoxHeight: comboBoxHeight
        //comboBoxWidth: comboBoxWidth
    }

/*
    ComboBoxRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Auto Exposure Mode"
        model: [ CameraItem.ExposureMode.Normal, 
                 CameraItem.ExposureMode.Short, 
                 CameraItem.ExposureMode.Long, 
                 CameraItem.ExposureMode.Custom]
        selectionTargetValue: cameraItem.aemode

        comboBoxHeight: comboBoxHeight
        comboBoxWidth: comboBoxWidth
    }

    ComboBoxRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Auto Focus Mode"
        model: [ CameraItem.ExposureMode.Manual, 
                 CameraItem.ExposureMode.Auto, 
                 CameraItem.ExposureMode.Continuous]
        selectionTargetValue: cameraItem.afmode

        comboBoxHeight: comboBoxHeight
        comboBoxWidth: comboBoxWidth
    }
    */

    SwitchRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "HDR"
        switchTargetValue: cameraItem.hdr

        onSwitchValueChanged: {
            cameraItem.hdr = value
        }
    }

    SwitchRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Vertical Flip"
        switchTargetValue: cameraItem.vflip

        onSwitchValueChanged: {
            cameraItem.vflip = value
        }
    }

    SwitchRow {
        height: rowHeight
        width: parent.width - sideMargin
        anchors.horizontalCenter: parent.horizontalCenter

        title: "Horizontal Flip"
        switchTargetValue: cameraItem.hflip

        onSwitchValueChanged: {
            cameraItem.hflip = value
        }
    }
}
