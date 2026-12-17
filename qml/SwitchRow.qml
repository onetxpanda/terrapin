import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Rectangle {
    id: _row

    property alias title: _message.text
    property bool switchTargetValue: false
    signal switchValueChanged(bool value)

    Layout.fillWidth: true
    implicitHeight: 68
    radius: 10
    color: _row.enabled ? "#1B232C" : "#141A21"
    border.color: _row.enabled ? "#283340" : "#1D242C"
    border.width: 1
    opacity: _row.enabled ? 1.0 : 0.55

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 20
        anchors.rightMargin: 20
        spacing: 16

        Text {
            id: _message
            Layout.fillWidth: true
            color: _row.enabled ? "#F0F4F8" : "#7D8B99"
            font.pixelSize: 20
            font.weight: Font.Medium
            elide: Text.ElideRight
        }

        Switch {
            id: _switch
            checked: _row.switchTargetValue
            enabled: _row.enabled

            indicator: Rectangle {
                implicitWidth: 64
                implicitHeight: 36
                x: _switch.leftPadding
                y: parent.height / 2 - height / 2
                radius: 18
                color: _switch.checked ? "#2CA67A" : "#323F4D"
                border.color: _switch.checked ? "#35BC8C" : "#445466"
                border.width: 1

                Behavior on color {
                    ColorAnimation { duration: 140 }
                }

                Rectangle {
                    x: _switch.checked ? parent.width - width - 4 : 4
                    y: (parent.height - height) / 2
                    width: 28
                    height: 28
                    radius: 14
                    color: "#FFFFFF"

                    Behavior on x {
                        NumberAnimation { duration: 140; easing.type: Easing.OutCubic }
                    }
                }
            }

            onToggled: {
                _row.switchValueChanged(checked)
            }
        }
    }
}
