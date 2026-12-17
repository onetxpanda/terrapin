import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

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
