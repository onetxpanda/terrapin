import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    property alias title: _message.text
    property bool enable: true

    property alias switchTargetValue: _switch.checked
    signal switchValueChanged(bool value)

    Text {
        id: _message
        color: enable ? "white" : "grey"
        font.pointSize: fontSize
        font.bold: true
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
    }

    Switch {
        id: _switch
        anchors.right: parent.right
        anchors.verticalCenter: _message.verticalCenter
        enabled: enable

        onCheckedChanged: function() {
            switchValueChanged(checked)
        }

        Component.onCompleted: {
            checked = switchTargetValue
        }
    }
}
