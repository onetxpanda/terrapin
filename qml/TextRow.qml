import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    property alias title: _message.text
    property alias value: _text.text

    Text {
        id: _message
        color: "white"
        font.pointSize: fontSize
        font.bold: true
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
    }

    Text {
        id: _text
        color: "white"
        font.pointSize: fontSize
        font.bold: false
        anchors.right: parent.right
        anchors.verticalCenter: _message.verticalCenter
    }
}
