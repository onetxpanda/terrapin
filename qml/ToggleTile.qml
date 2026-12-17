import QtQuick 2.15
import QtQuick.Layouts 1.15

Rectangle {
    id: _tile

    property string title: ""
    property string subtitle: ""
    property string iconGlyph: ""
    property string iconFontFamily: ""
    property bool checked: false
    signal toggled(bool value)

    Layout.fillWidth: true
    implicitHeight: 118
    radius: 14
    color: !_tile.enabled ? "#141A21" : (_tile.checked ? "#1A3A30" : (_mouse.pressed ? "#222C37" : "#1B232C"))
    border.color: !_tile.enabled ? "#1D242C" : (_tile.checked ? "#2CA67A" : "#283340")
    border.width: _tile.checked && _tile.enabled ? 1.5 : 1
    opacity: _tile.enabled ? 1.0 : 0.45

    Behavior on color {
        ColorAnimation { duration: 140 }
    }
    Behavior on border.color {
        ColorAnimation { duration: 140 }
    }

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
                color: _tile.checked && _tile.enabled ? "#2CA67A" : "#25303C"

                Behavior on color {
                    ColorAnimation { duration: 140 }
                }

                Text {
                    anchors.centerIn: parent
                    text: _tile.iconGlyph
                    font.family: _tile.iconFontFamily
                    font.pixelSize: 24
                    color: _tile.checked && _tile.enabled ? "#FFFFFF" : "#8EA0B5"
                }
            }

            Item {
                Layout.fillWidth: true
            }

            Rectangle {
                width: 52
                height: 26
                radius: 13
                color: _tile.checked && _tile.enabled ? "#235243" : "#141A21"
                border.color: _tile.checked && _tile.enabled ? "#2CA67A" : "#2A3542"
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: _tile.checked ? qsTr("ON") : qsTr("OFF")
                    color: _tile.checked && _tile.enabled ? "#4CD4A4" : "#7D8B99"
                    font.pixelSize: 12
                    font.bold: true
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Text {
                Layout.fillWidth: true
                text: _tile.title
                color: _tile.enabled ? "#F4F7FA" : "#7D8B99"
                font.pixelSize: 18
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            Text {
                Layout.fillWidth: true
                visible: _tile.subtitle.length > 0
                text: _tile.subtitle
                color: _tile.checked && _tile.enabled ? "#9ADBC4" : "#8A9BAE"
                font.pixelSize: 13
                elide: Text.ElideRight
            }
        }
    }

    MouseArea {
        id: _mouse
        anchors.fill: parent
        enabled: _tile.enabled
        onClicked: {
            _tile.toggled(!_tile.checked)
        }
    }
}
