import QtQuick 2.15
import QtQuick.Layouts 1.15

Rectangle {
    id: _tile

    property string title: ""
    property string subtitle: ""
    property string valueText: ""
    property string iconGlyph: ""
    property string iconFontFamily: ""
    property color accentColor: "#4CD4A4"
    property bool showSignalBars: false
    property int signalBars: 0
    property bool clickable: false
    signal clicked()

    Layout.fillWidth: true
    implicitHeight: 118
    radius: 14
    color: _tile.clickable && _statusMouse.pressed ? "#222C37" : "#1B232C"
    border.color: "#283340"
    border.width: 1

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 8

        RowLayout {
            Layout.fillWidth: true

            Rectangle {
                width: 44
                height: 44
                radius: 22
                color: "#25303C"

                Text {
                    anchors.centerIn: parent
                    text: _tile.iconGlyph
                    font.family: _tile.iconFontFamily
                    font.pixelSize: 24
                    color: _tile.accentColor
                }
            }

            Item {
                Layout.fillWidth: true
            }

            Text {
                visible: !_tile.showSignalBars && _tile.valueText.length > 0
                text: _tile.valueText
                color: _tile.accentColor
                font.pixelSize: 24
                font.bold: true
            }

            Row {
                visible: _tile.showSignalBars
                spacing: 5
                height: 28

                Repeater {
                    model: 4

                    Rectangle {
                        width: 7
                        height: 10 + index * 6
                        radius: 3
                        anchors.bottom: parent.bottom
                        color: (index + 1) <= _tile.signalBars ? _tile.accentColor : "#2D3946"
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Text {
                Layout.fillWidth: true
                text: _tile.title
                color: "#F4F7FA"
                font.pixelSize: 18
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            Text {
                Layout.fillWidth: true
                visible: _tile.subtitle.length > 0
                text: _tile.subtitle
                color: "#8A9BAE"
                font.pixelSize: 13
                elide: Text.ElideRight
            }
        }
    }

    MouseArea {
        id: _statusMouse
        anchors.fill: parent
        enabled: _tile.clickable
        onClicked: {
            _tile.clicked()
        }
    }
}
