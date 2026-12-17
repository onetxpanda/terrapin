import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    width: 192
    height: childrenRect.height

    property int measuredCameraFramerate: 0

    property int textFontSize: 24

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

