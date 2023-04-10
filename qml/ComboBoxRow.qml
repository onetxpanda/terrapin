import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15


Item {
    property alias title: _message.text
    property alias model: _comboBox.model
    property string selectionTargetValue
    signal comboBoxValueChanged(string value)

    //property alias comboBoxHeight: _comboBox.height
    //property alias comboBoxWidth: _comboBox.width

    Text {
        id: _message
        color: "white"
        font.pointSize: fontSize
        font.bold: true
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
    }

    ComboBox {
        id: _comboBox
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter

        Component.onCompleted: {
            console.log(`Combobox setup: ${comboBoxWidth}:${comboBoxHeight} maxComboBoxPopupHeight: ${maxComboBoxPopupHeight}`)

            popup.contentItem.implicitHeight = Qt.binding(function () {
                return Math.min(maxComboBoxPopupHeight, popup.contentItem.contentHeight);
            });

            console.log(`Combobox received model: ${model}`)
            
            var i = indexOfValue(selectionTargetValue);
                            
            if (i >= 0) {
                console.log(`Restoring combobox with value: ${selectionTargetValue} index: ${i}`)
                currentIndex = i;
            }
        }

        onActivated: {
            comboBoxValueChanged(currentText);
        }
    }
}
