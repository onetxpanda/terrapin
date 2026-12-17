import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Rectangle {
    id: _row

    property alias title: _message.text
    property real min: 1
    property real max: 255
    property real stepSize: 1
    property int decimals: 0
    property string unit: ""
    property real sliderTargetValue: 0
    signal sliderValueChanged(real value)

    Layout.fillWidth: true
    implicitHeight: 92
    radius: 10
    color: _row.enabled ? "#1B232C" : "#141A21"
    border.color: _row.enabled ? "#283340" : "#1D242C"
    border.width: 1
    opacity: _row.enabled ? 1.0 : 0.55

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 20
        anchors.rightMargin: 20
        anchors.topMargin: 12
        anchors.bottomMargin: 10
        spacing: 6

        RowLayout {
            Layout.fillWidth: true

            Text {
                id: _message
                Layout.fillWidth: true
                color: "#F0F4F8"
                font.pixelSize: 20
                font.weight: Font.Medium
                elide: Text.ElideRight
            }

            Text {
                text: (_row.decimals > 0 ? _slider.value.toFixed(_row.decimals) : Math.round(_slider.value).toString()) + _row.unit
                color: "#4CD4A4"
                font.pixelSize: 20
                font.weight: Font.DemiBold
            }
        }

        Slider {
            id: _slider
            Layout.fillWidth: true
            from: _row.min
            to: _row.max
            stepSize: _row.stepSize
            value: _row.sliderTargetValue
            enabled: _row.enabled

            background: Rectangle {
                x: _slider.leftPadding
                y: _slider.topPadding + _slider.availableHeight / 2 - height / 2
                implicitWidth: 200
                implicitHeight: 8
                width: _slider.availableWidth
                height: implicitHeight
                radius: 4
                color: "#323F4D"

                Rectangle {
                    width: _slider.visualPosition * parent.width
                    height: parent.height
                    color: "#2CA67A"
                    radius: 4
                }
            }

            handle: Rectangle {
                x: _slider.leftPadding + _slider.visualPosition * (_slider.availableWidth - width)
                y: _slider.topPadding + _slider.availableHeight / 2 - height / 2
                implicitWidth: 28
                implicitHeight: 28
                radius: 14
                color: _slider.pressed ? "#E2F7EE" : "#FFFFFF"
                border.color: "#2CA67A"
                border.width: 2
            }

            onMoved: {
                _row.sliderValueChanged(_row.decimals > 0 ? value : Math.round(value))
            }
        }
    }
}
