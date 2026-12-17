import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

SettingsPanel {
    id: _streamingPanel
    property string iconFontFamily: ""
    property bool showKey: false

    function statusColor(status) {
        if (status === "Live") return "#4CD4A4"
        if (status === "Connecting") return "#F5B041"
        if (status.indexOf("Error") === 0) return "#E76F6F"
        return "#8A9BAE"
    }

    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 12
        rowSpacing: 12

        ToggleTile {
            title: qsTr("RTMP Streaming")
            subtitle: renderStream.rtmpEnabled ? qsTr("Encoding 1080p H.264") : qsTr("Encoder idle (off)")
            iconGlyph: "\uE0F2"
            iconFontFamily: _streamingPanel.iconFontFamily
            checked: renderStream.rtmpEnabled

            onToggled: {
                renderStream.rtmpEnabled = value
            }
        }

        StatusTile {
            title: qsTr("Stream Status")
            subtitle: renderStream.rtmpEnabled ? qsTr("Tap to reconnect") : qsTr("Disabled")
            valueText: renderStream.rtmpStatus
            iconGlyph: "\uE4DA"
            iconFontFamily: _streamingPanel.iconFontFamily
            accentColor: _streamingPanel.statusColor(renderStream.rtmpStatus)
            clickable: renderStream.rtmpEnabled

            onClicked: {
                renderStream.restartRtmp()
            }
        }
    }

    Text {
        Layout.fillWidth: true
        Layout.topMargin: 8
        text: qsTr("RTMP DESTINATION")
        color: "#7D8B99"
        font.pixelSize: 13
        font.bold: true
        font.letterSpacing: 1.2
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: 92
        radius: 12
        color: "#1B232C"
        border.color: _urlField.activeFocus ? "#4CD4A4" : "#283340"
        border.width: 1

        ColumnLayout {
            anchors.fill: parent
            anchors.leftMargin: 18
            anchors.rightMargin: 18
            anchors.topMargin: 10
            anchors.bottomMargin: 10
            spacing: 6

            Text {
                text: qsTr("Server URL")
                color: "#98A8B8"
                font.pixelSize: 13
                font.weight: Font.Medium
            }

            TextField {
                id: _urlField
                Layout.fillWidth: true
                Layout.preferredHeight: 42
                text: renderStream.rtmpUrl
                placeholderText: "rtmp://a.rtmp.youtube.com/live2"
                placeholderTextColor: "#5C6B7A"
                color: "#F0F4F8"
                font.pixelSize: 16
                selectByMouse: true

                background: Rectangle {
                    radius: 8
                    color: "#11171E"
                    border.color: _urlField.activeFocus ? "#4CD4A4" : "#25303C"
                    border.width: 1
                }

                onEditingFinished: {
                    renderStream.rtmpUrl = text
                }
            }
        }
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: 92
        radius: 12
        color: "#1B232C"
        border.color: _keyField.activeFocus ? "#4CD4A4" : "#283340"
        border.width: 1

        ColumnLayout {
            anchors.fill: parent
            anchors.leftMargin: 18
            anchors.rightMargin: 18
            anchors.topMargin: 10
            anchors.bottomMargin: 10
            spacing: 6

            RowLayout {
                Layout.fillWidth: true

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Stream Key")
                    color: "#98A8B8"
                    font.pixelSize: 13
                    font.weight: Font.Medium
                }

                Text {
                    text: _streamingPanel.showKey ? qsTr("Hide") : qsTr("Show")
                    color: "#4CD4A4"
                    font.pixelSize: 13
                    font.bold: true

                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -6
                        onClicked: _streamingPanel.showKey = !_streamingPanel.showKey
                    }
                }
            }

            TextField {
                id: _keyField
                Layout.fillWidth: true
                Layout.preferredHeight: 42
                text: renderStream.rtmpStreamKey
                echoMode: _streamingPanel.showKey ? TextInput.Normal : TextInput.Password
                placeholderText: qsTr("Optional stream key")
                placeholderTextColor: "#5C6B7A"
                color: "#F0F4F8"
                font.pixelSize: 16
                selectByMouse: true

                background: Rectangle {
                    radius: 8
                    color: "#11171E"
                    border.color: _keyField.activeFocus ? "#4CD4A4" : "#25303C"
                    border.width: 1
                }

                onEditingFinished: {
                    renderStream.rtmpStreamKey = text
                }
            }
        }
    }

    Text {
        Layout.fillWidth: true
        Layout.topMargin: 8
        text: qsTr("ENCODING")
        color: "#7D8B99"
        font.pixelSize: 13
        font.bold: true
        font.letterSpacing: 1.2
    }

    ComboBoxRow {
        title: qsTr("Audio Track")
        model: [
            { text: qsTr("Silent AAC (YouTube)"), value: 0 },
            { text: qsTr("None (Video Only)"), value: 1 }
        ]
        selectionTargetValue: renderStream.rtmpAudioMode

        onComboBoxValueChanged: {
            renderStream.rtmpAudioMode = parseInt(value)
        }
    }

    ComboBoxRow {
        title: qsTr("Video Bitrate")
        model: [
            { text: qsTr("2 Mbps (2000 kbps)"), value: 2000 },
            { text: qsTr("4 Mbps (4000 kbps)"), value: 4000 },
            { text: qsTr("6 Mbps (6000 kbps)"), value: 6000 },
            { text: qsTr("8 Mbps (8000 kbps)"), value: 8000 }
        ]
        selectionTargetValue: renderStream.rtmpBitrateKbps

        onComboBoxValueChanged: {
            renderStream.rtmpBitrateKbps = parseInt(value)
        }
    }
}
