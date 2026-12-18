import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Image {
    id: _image
    source: "qrc:/images/breaking-news.png"

    property bool active: false
    property alias headline: _headline.text
    property int textSize: 48

    visible: opacity > 0.01
    opacity: active ? 1.0 : 0.0

    Behavior on opacity {
        NumberAnimation { duration: 240; easing.type: Easing.OutCubic }
    }

    function updateTime() {
        _time.text = Qt.formatTime(new Date(), "h:mm:ss AP").slice(0, -2);
    }

    Component.onCompleted: updateTime()
    onActiveChanged: if (active) updateTime()

    Timer {
        interval: 1000
        running: _image.active
        repeat: true
        onTriggered: _image.updateTime()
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
        anchors.left: parent.left
        anchors.leftMargin: 312
        anchors.right: parent.right
        anchors.rightMargin: 28
        color: "black"
        font.family: "Helvetica"
        font.bold: true
        font.pixelSize: textSize
        elide: Text.ElideRight
        style: Text.Raised
        styleColor: "black"
    }
}

