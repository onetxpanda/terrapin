import QtQuick 2.15
import QtQuick.Layouts 1.15

Rectangle {
    id: _row

    property alias title: _message.text
    property alias value: _text.text
    property color valueColor: "#C8D4E0"

    Layout.fillWidth: true
    implicitHeight: 68
    radius: 10
    color: "#1B232C"
    border.color: "#283340"
    border.width: 1

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 20
        anchors.rightMargin: 20
        spacing: 16

        Text {
            id: _message
            Layout.fillWidth: true
            color: "#F0F4F8"
            font.pixelSize: 20
            font.weight: Font.Medium
            elide: Text.ElideRight
        }

        Text {
            id: _text
            color: _row.valueColor
            font.pixelSize: 20
            font.weight: Font.DemiBold
        }
    }
}
