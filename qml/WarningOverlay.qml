import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    height: parent.height

    property alias text: _text.text

    property int warningFontSize
        
    Text {
        id: _text
        anchors.fill: parent
        color: "red"
        font.family: "Helvetica"
        font.bold: true
        font.pixelSize: warningFontSize
        style: Text.Raised
        styleColor: "black"
        verticalAlignment: Text.AlignVCenter
    }
}

