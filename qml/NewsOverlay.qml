import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Image {
    id: _image
    source: "qrc:/images/breaking-news.png"

    property alias headline: _headline.text
    property int textSize: 48

    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: function updateTime() {
            _time.text = Qt.formatTime(new Date(), "h:mm:ss AP").slice(0, -2);
        }
    }

    Text {
        id: _time
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 15
        anchors.left: parent.left
        anchors.leftMargin: 36
        color: "white"
        font.family: "Helvetica"
        font.bold: true
        font.pixelSize: textSize
        style: Text.Raised
        styleColor: "black"
    }

    Text {
        id: _headline
        anchors.verticalCenter: _time.verticalCenter
        anchors.left:  parent.left
        anchors.leftMargin: 312
        color: "black"
        font.family: "Helvetica"
        font.bold: true
        font.pixelSize: textSize
        style: Text.Raised
        styleColor: "black"
    }
}

