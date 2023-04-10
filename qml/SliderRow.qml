import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    property alias title: _message.text
    
    property alias min: _slider.from
    property alias max: _slider.to

    property alias sliderTargetValue: _slider.value
    signal sliderValueChanged(int value)

    Text {
        id: _message
        color: "white"
        font.pointSize: fontSize
        font.bold: true
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
    }

    Slider {
        id: _slider
        anchors.right: parent.right
        anchors.verticalCenter: _message.verticalCenter
        width: sliderWidth

        from: 1
        to: 255

        onMoved: function() {
            sliderValueChanged(value)
        }

        Component.onCompleted: {
            value = sliderTargetValue
        }
    }
}
