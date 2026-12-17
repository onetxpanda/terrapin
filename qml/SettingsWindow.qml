import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

import ReTerminal 1.0
import SensorTypes 1.0

Rectangle {
    id: _settingsWindow

    signal close()
    property int currentSection: 0

    FontLoader {
        id: phosphorFont
        source: "qrc:/fonts/Phosphor.ttf"
    }

    readonly property var sections: [
        { title: qsTr("Display"), subtitle: qsTr("Backlight and live HUD overlays"), icon: "\uE32E" },
        { title: qsTr("Alerts"), subtitle: qsTr("Safety alarms and habitat thresholds"), icon: "\uE5E8" },
        { title: qsTr("Cameras"), subtitle: qsTr("Local cameras and go2rtc remote streams"), icon: "\uE10E" },
        { title: qsTr("Streaming"), subtitle: qsTr("Outgoing RTMP live broadcast"), icon: "\uE0F2" },
        { title: qsTr("Home Assistant"), subtitle: qsTr("Connection and entity mapping"), icon: "\uE2C2" },
        { title: qsTr("Bluetooth LE"), subtitle: qsTr("Direct SwitchBot sensor addresses"), icon: "\uE0DA" }
    ]

    color: "#E80B1016"

    MouseArea {
        anchors.fill: parent
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: 24
        radius: 16
        color: "#11171E"
        border.color: "#25303C"
        border.width: 1
        clip: true

        RowLayout {
            anchors.fill: parent
            spacing: 0

            Rectangle {
                Layout.preferredWidth: 268
                Layout.fillHeight: true
                color: "#0D1218"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 18
                    spacing: 8

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.bottomMargin: 8
                        spacing: 6

                        Text {
                            text: qsTr("Settings")
                            color: "#F4F7FA"
                            font.pixelSize: 28
                            font.bold: true
                        }

                        RowLayout {
                            spacing: 8

                            Rectangle {
                                width: 10
                                height: 10
                                radius: 5
                                color: sensors.connectionState === SensorTypes.Connection.Connected ? "#2ECC71" : "#E74C3C"
                            }

                            Text {
                                text: (sensors.connectionState === SensorTypes.Connection.Connected ? qsTr("Connected") : qsTr("Disconnected")) + "  \u00B7  " + reTerminal.wifiRSSI + " dBm"
                                color: "#98A8B8"
                                font.pixelSize: 14
                            }
                        }
                    }

                    Repeater {
                        model: _settingsWindow.sections

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 56
                            radius: 10
                            color: _settingsWindow.currentSection === index ? "#1D3B32" : (_navMouse.pressed ? "#18212B" : "transparent")
                            border.color: _settingsWindow.currentSection === index ? "#2CA67A" : "transparent"
                            border.width: 1

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 14
                                spacing: 12

                                Rectangle {
                                    width: 4
                                    height: 24
                                    radius: 2
                                    color: _settingsWindow.currentSection === index ? "#4CD4A4" : "transparent"
                                }

                                Text {
                                    text: modelData.icon
                                    font.family: phosphorFont.name
                                    font.pixelSize: 22
                                    color: _settingsWindow.currentSection === index ? "#4CD4A4" : "#8A9BAE"
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.title
                                    color: _settingsWindow.currentSection === index ? "#F4F7FA" : "#A7B6C6"
                                    font.pixelSize: 19
                                    font.weight: _settingsWindow.currentSection === index ? Font.DemiBold : Font.Normal
                                    elide: Text.ElideRight
                                }
                            }

                            MouseArea {
                                id: _navMouse
                                anchors.fill: parent
                                onClicked: {
                                    _settingsWindow.currentSection = index
                                }
                            }
                        }
                    }

                    Item {
                        Layout.fillHeight: true
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 58
                        radius: 10
                        color: _closeMouse.pressed ? "#238A64" : "#2CA67A"

                        Text {
                            anchors.centerIn: parent
                            text: qsTr("Done")
                            color: "#FFFFFF"
                            font.pixelSize: 20
                            font.bold: true
                        }

                        MouseArea {
                            id: _closeMouse
                            anchors.fill: parent
                            onClicked: {
                                _settingsWindow.close()
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                color: "#222D38"
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 84
                    color: "#11171E"

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 24
                        anchors.rightMargin: 24
                        spacing: 14

                        Rectangle {
                            width: 46
                            height: 46
                            radius: 12
                            color: "#1A3A30"
                            border.color: "#2CA67A"
                            border.width: 1

                            Text {
                                anchors.centerIn: parent
                                text: _settingsWindow.sections[_settingsWindow.currentSection].icon
                                font.family: phosphorFont.name
                                font.pixelSize: 24
                                color: "#4CD4A4"
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Text {
                                text: _settingsWindow.sections[_settingsWindow.currentSection].title
                                color: "#F4F7FA"
                                font.pixelSize: 24
                                font.bold: true
                            }

                            Text {
                                text: _settingsWindow.sections[_settingsWindow.currentSection].subtitle
                                color: "#8A9BAE"
                                font.pixelSize: 15
                            }
                        }
                    }

                    Rectangle {
                        anchors.bottom: parent.bottom
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 1
                        color: "#222D38"
                    }
                }

                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: _settingsWindow.currentSection

                    DisplaySettings {
                        id: displaySettingsPanel
                        iconFontFamily: phosphorFont.name
                    }

                    AlertSettings {
                        id: alertSettingsPanel
                        iconFontFamily: phosphorFont.name
                    }

                    CameraSettings {
                        id: cameraSettingsPanel
                        iconFontFamily: phosphorFont.name
                    }

                    StreamingSettings {
                        id: streamingSettingsPanel
                        iconFontFamily: phosphorFont.name
                    }

                    HomeAssistantSettings {
                        id: haSettingsPanel
                        iconFontFamily: phosphorFont.name
                    }

                    BLESettings {
                        id: bleSettingsPanel
                        iconFontFamily: phosphorFont.name
                    }
                }
            }
        }
    }
}
