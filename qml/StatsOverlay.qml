import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    width: 192
    height: 240

    property int measuredCameraFramerate: 0

    property int textFontSize: 24

    Column {
        id: _col
        anchors.fill: parent

        Text {
            id: measuredCameraFramerateOverlay
            color: "white"
            font.family: "Helvetica"
            font.bold: true
            font.pixelSize: textFontSize
            style: Text.Raised
            styleColor: color
            width: parent.width
            horizontalAlignment: Text.AlignLeft

            text: `${measuredCameraFramerate}fps`
        }
    }
}

