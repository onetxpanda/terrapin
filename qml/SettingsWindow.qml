import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

import ReTerminal 1.0

Item {
    id: _settingsWindow

    signal close()

    Button {
        id: closeButton
        text: "X"
        // make a square button based on the height of the tab bar
        width: bar.height
        height: bar.height

        anchors.top: parent.top
        anchors.left: parent.left

        onClicked: function() {
            _settingsWindow.close()
        }
    }

    TabBar {
        id: bar
        anchors.top: parent.top
        anchors.left: closeButton.right
        anchors.right: parent.right
        
        TabButton {
            text: qsTr("System")
        }

        /*
        TabButton {
            text: qsTr("HomeAssistant")
        }

        TabButton {
            text: qsTr("BLE")
        }
        */
        
        TabButton {
            text: qsTr("Camera")
        }
    }

    StackLayout {
        anchors.top: bar.bottom
        anchors.topMargin: 18
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        currentIndex: bar.currentIndex
        
        SystemSettings {
            id: systemSettings
            maxComboBoxPopupHeight: parent.height
        }

        /*
        HomeAssistantSettings {
            id: homeAssistantSettings
            maxComboBoxPopupHeight: parent.height
        }

        BLESettings {
            id: bleSetttings
            maxComboBoxPopupHeight: parent.height
        }*/

        CameraSettings {
            id: cameraSettings
            maxComboBoxPopupHeight: parent.height
        }
    }
}
