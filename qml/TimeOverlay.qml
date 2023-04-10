import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    height: parent.height

    property int timeFontSize

    Text {
        id: _time
        anchors.fill: parent
        color: "white"
        font.family: "Helvetica"
        font.bold: true
        font.pixelSize: timeFontSize
        style: Text.Raised
        styleColor: "black"
        leftPadding: 12
        verticalAlignment: Text.AlignVCenter
    }

    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: function updateTime() {
            _time.text = Qt.formatTime(new Date(), "h:mm:ss AP");
        }
    }
}
