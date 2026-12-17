import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

import CameraItem 1.0

SettingsPanel {
    id: _cameraPanel
    property string iconFontFamily: ""

    function formatStreamTitle(name) {
        return name.replace(/_/g, " ").replace(/\b\w/g, function(c) { return c.toUpperCase() })
    }

    Text {
        Layout.fillWidth: true
        text: qsTr("LOCAL CAMERAS")
        color: "#7D8B99"
        font.pixelSize: 13
        font.bold: true
        font.letterSpacing: 1.2
    }

    StatusTile {
        visible: cameraManager.cameraCount === 0
        title: qsTr("No Local Cameras")
        subtitle: qsTr("Attach a CSI or USB camera to configure local hardware controls")
        valueText: "0"
        iconGlyph: "\uE10E"
        iconFontFamily: _cameraPanel.iconFontFamily
        accentColor: "#8A9BAE"
    }

    GridLayout {
        visible: cameraManager.cameraCount > 0
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 12
        rowSpacing: 12

        ToggleTile {
            visible: cameraManager.cameraCount > 0
            title: qsTr("Local Camera 0")
            subtitle: cameraManager.cameraCount > 0 ? cameraManager.availableCameras[0] : ""
            iconGlyph: "\uE10E"
            iconFontFamily: _cameraPanel.iconFontFamily
            checked: settings.localCamera0Enabled

            onToggled: {
                settings.localCamera0Enabled = value
            }
        }

        ToggleTile {
            visible: cameraManager.cameraCount > 1
            title: qsTr("Local Camera 1")
            subtitle: cameraManager.cameraCount > 1 ? cameraManager.availableCameras[1] : ""
            iconGlyph: "\uE10E"
            iconFontFamily: _cameraPanel.iconFontFamily
            checked: settings.localCamera1Enabled

            onToggled: {
                settings.localCamera1Enabled = value
            }
        }
    }

    Text {
        visible: window.activeLocalCamera !== null
        Layout.fillWidth: true
        Layout.topMargin: 8
        text: qsTr("LOCAL CAMERA CONTROLS")
        color: "#7D8B99"
        font.pixelSize: 13
        font.bold: true
        font.letterSpacing: 1.2
    }

    GridLayout {
        visible: window.activeLocalCamera !== null
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 12
        rowSpacing: 12

        ToggleTile {
            title: qsTr("HDR")
            subtitle: qsTr("Single exposure HDR")
            iconGlyph: "\uE6A2"
            iconFontFamily: _cameraPanel.iconFontFamily
            checked: window.activeLocalCamera ? window.activeLocalCamera.hdr : false

            onToggled: {
                if (window.activeLocalCamera) {
                    window.activeLocalCamera.hdr = value
                }
            }
        }

        ToggleTile {
            title: qsTr("Rotate 180\u00B0")
            subtitle: window.activeLocalCamera && window.activeLocalCamera.orientation === CameraItem.Orientation.Rotate180 ? qsTr("Inverted mount") : qsTr("Standard mount")
            iconGlyph: "\uE7A4"
            iconFontFamily: _cameraPanel.iconFontFamily
            checked: window.activeLocalCamera ? window.activeLocalCamera.orientation === CameraItem.Orientation.Rotate180 : false

            onToggled: {
                if (window.activeLocalCamera) {
                    window.activeLocalCamera.orientation = value ? CameraItem.Orientation.Rotate180 : CameraItem.Orientation.Rotate0
                }
            }
        }
    }

    ComboBoxRow {
        visible: window.activeLocalCamera !== null
        title: qsTr("Framerate")
        model: [
            { text: "15 fps", value: 15 },
            { text: "24 fps", value: 24 },
            { text: "25 fps", value: 25 },
            { text: "30 fps", value: 30 },
            { text: "48 fps", value: 48 },
            { text: "60 fps", value: 60 }
        ]
        selectionTargetValue: window.activeLocalCamera ? window.activeLocalCamera.framerate : 30

        onComboBoxValueChanged: {
            if (window.activeLocalCamera) {
                window.activeLocalCamera.framerate = parseInt(value)
            }
        }
    }

    ComboBoxRow {
        visible: window.activeLocalCamera !== null
        title: qsTr("Exposure Mode")
        model: [
            { text: qsTr("Normal"), value: CameraItem.ExposureMode.Normal },
            { text: qsTr("Short"), value: CameraItem.ExposureMode.Short },
            { text: qsTr("Long"), value: CameraItem.ExposureMode.Long },
            { text: qsTr("Custom"), value: CameraItem.ExposureMode.Custom }
        ]
        selectionTargetValue: window.activeLocalCamera ? window.activeLocalCamera.aemode : CameraItem.ExposureMode.Normal

        onComboBoxValueChanged: {
            if (window.activeLocalCamera) {
                window.activeLocalCamera.aemode = value
            }
        }
    }

    ComboBoxRow {
        visible: window.activeLocalCamera !== null
        title: qsTr("Autofocus Mode")
        model: [
            { text: qsTr("Manual"), value: CameraItem.AutoFocusMode.Manual },
            { text: qsTr("Auto"), value: CameraItem.AutoFocusMode.Auto },
            { text: qsTr("Continuous"), value: CameraItem.AutoFocusMode.Continuous }
        ]
        selectionTargetValue: window.activeLocalCamera ? window.activeLocalCamera.afmode : CameraItem.AutoFocusMode.Manual

        onComboBoxValueChanged: {
            if (window.activeLocalCamera) {
                window.activeLocalCamera.afmode = value
            }
        }
    }

    SliderRow {
        visible: window.activeLocalCamera !== null
        title: qsTr("Lens Position")
        min: 0.0
        max: 1.0
        stepSize: 0.05
        decimals: 2
        sliderTargetValue: window.activeLocalCamera ? window.activeLocalCamera.lensPosition : 0.5

        onSliderValueChanged: {
            if (window.activeLocalCamera) {
                window.activeLocalCamera.lensPosition = value
            }
        }
    }

    SliderRow {
        visible: window.activeLocalCamera !== null
        title: qsTr("Brightness")
        min: 0.0
        max: 1.0
        stepSize: 0.05
        decimals: 2
        sliderTargetValue: window.activeLocalCamera ? window.activeLocalCamera.brightness : 0.5

        onSliderValueChanged: {
            if (window.activeLocalCamera) {
                window.activeLocalCamera.brightness = value
            }
        }
    }

    Text {
        visible: window.enabledLocalCameraIndices.length > 0
        Layout.fillWidth: true
        Layout.topMargin: 8
        text: qsTr("LOCAL PRIVACY BLACKOUT")
        color: "#7D8B99"
        font.pixelSize: 13
        font.bold: true
        font.letterSpacing: 1.2
    }

    Repeater {
        model: window.enabledLocalCameraIndices

        Rectangle {
            id: _localMaskCard
            Layout.fillWidth: true
            Layout.preferredHeight: 68
            radius: 12

            readonly property string camKey: "local_" + modelData
            readonly property int _rev: maskManager.revision
            readonly property bool maskEnabled: _rev >= 0 && maskManager.isEnabled(camKey)
            readonly property string maskSummary: _rev >= 0 ? maskManager.summary(camKey) : qsTr("Off")

            color: maskEnabled ? "#142724" : "#161E27"
            border.color: maskEnabled ? "#2CA67A" : "#25303C"
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 14
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Text {
                        text: qsTr("Local Camera ") + modelData
                        color: "#F0F4F8"
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                    }

                    Text {
                        text: _localMaskCard.maskSummary
                        color: _localMaskCard.maskEnabled ? "#7BE0BC" : "#8A9BAE"
                        font.pixelSize: 13
                    }
                }

                Rectangle {
                    implicitWidth: 64
                    implicitHeight: 34
                    radius: 17
                    color: _localMaskCard.maskEnabled ? "#2CA67A" : "#25303C"

                    Text {
                        anchors.centerIn: parent
                        text: _localMaskCard.maskEnabled ? qsTr("ON") : qsTr("OFF")
                        color: _localMaskCard.maskEnabled ? "#FFFFFF" : "#98A8B8"
                        font.pixelSize: 13
                        font.bold: true
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: maskManager.setEnabled(_localMaskCard.camKey, !_localMaskCard.maskEnabled)
                    }
                }

                Rectangle {
                    implicitWidth: _localEditTxt.implicitWidth + 22
                    implicitHeight: 34
                    radius: 8
                    color: "#1A2530"
                    border.color: "#3A4B5C"
                    border.width: 1

                    Text {
                        id: _localEditTxt
                        anchors.centerIn: parent
                        text: qsTr("Edit Mask")
                        color: "#E4ECF4"
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: window.openMaskEditor(index, _localMaskCard.camKey, qsTr("Local Camera ") + modelData)
                    }
                }
            }
        }
    }

    Text {
        Layout.fillWidth: true
        Layout.topMargin: 8
        text: qsTr("REMOTE CAMERAS (GO2RTC)")
        color: "#7D8B99"
        font.pixelSize: 13
        font.bold: true
        font.letterSpacing: 1.2
    }

    StatusTile {
        title: qsTr("go2rtc Server")
        subtitle: go2rtc.host + ":" + go2rtc.apiPort + "  \u00B7  " + (go2rtc.probing ? qsTr("Probing streams...") : (go2rtc.online ? go2rtc.hwDecodeSummary : qsTr("Offline (tap to retry)")))
        valueText: go2rtc.online ? (go2rtc.cameraGroups.length + qsTr(" cams")) : qsTr("Offline")
        iconGlyph: "\uE0F2"
        iconFontFamily: _cameraPanel.iconFontFamily
        accentColor: go2rtc.online ? "#4CD4A4" : "#E76F6F"
        clickable: true

        onClicked: {
            go2rtc.forceRefresh()
        }
    }

    ComboBoxRow {
        title: qsTr("Minimum Resolution")
        model: [
            { text: qsTr("All Streams"), value: 0 },
            { text: qsTr("720p (HD)"), value: 720 },
            { text: qsTr("1080p (Full HD)"), value: 1080 },
            { text: qsTr("1440p (2K / 4K)"), value: 1440 }
        ]
        selectionTargetValue: go2rtc.minResolutionHeight

        onComboBoxValueChanged: {
            go2rtc.minResolutionHeight = parseInt(value)
        }
    }

    ComboBoxRow {
        title: qsTr("Decode Limit")
        model: [
            { text: qsTr("Hardware Only (\u22641080p H264 / \u22644K H265)"), value: 0 },
            { text: qsTr("HW Preferred + \u22641440p SW"), value: 1 },
            { text: qsTr("HW Preferred + Unlimited SW"), value: 2 }
        ]
        selectionTargetValue: go2rtc.decodePolicy

        onComboBoxValueChanged: {
            go2rtc.decodePolicy = parseInt(value)
        }
    }

    Repeater {
        model: go2rtc.cameraGroups

        Rectangle {
            id: _camCard
            Layout.fillWidth: true
            implicitHeight: _camCardCol.implicitHeight + 28
            radius: 12

            readonly property string gKey: modelData.groupKey
            readonly property bool camEnabled: modelData.enabled
            readonly property int _rev: maskManager.revision
            readonly property bool maskEnabled: _rev >= 0 && maskManager.isEnabled(gKey)
            readonly property string maskSummary: _rev >= 0 ? maskManager.summary(gKey) : qsTr("Off")

            color: camEnabled ? "#142724" : "#161E27"
            border.color: camEnabled ? "#2CA67A" : "#25303C"
            border.width: 1

            ColumnLayout {
                id: _camCardCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 14
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    Rectangle {
                        width: 40
                        height: 40
                        radius: 10
                        color: _camCard.camEnabled ? "#1D3B32" : "#1F2935"

                        Text {
                            anchors.centerIn: parent
                            text: "\uE4DA"
                            font.family: _cameraPanel.iconFontFamily
                            font.pixelSize: 20
                            color: _camCard.camEnabled ? "#4CD4A4" : "#8A9BAE"
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Text {
                            text: modelData.title
                            color: "#F0F4F8"
                            font.pixelSize: 18
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }

                        Text {
                            text: modelData.selectedDetail + (_camCard.maskEnabled ? ("  \u00B7  " + _camCard.maskSummary) : "")
                            color: _camCard.camEnabled ? "#7BE0BC" : "#8A9BAE"
                            font.pixelSize: 13
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    Rectangle {
                        implicitWidth: 68
                        implicitHeight: 38
                        radius: 19
                        color: _camCard.camEnabled ? "#2CA67A" : "#25303C"

                        Text {
                            anchors.centerIn: parent
                            text: _camCard.camEnabled ? qsTr("ON") : qsTr("OFF")
                            color: _camCard.camEnabled ? "#FFFFFF" : "#98A8B8"
                            font.pixelSize: 13
                            font.bold: true
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                go2rtc.setCameraEnabled(_camCard.gKey, !_camCard.camEnabled)
                            }
                        }
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: 8

                    Repeater {
                        model: modelData.variants

                        Rectangle {
                            id: _varChip
                            implicitWidth: _varTxt.implicitWidth + 22
                            implicitHeight: 34
                            radius: 8
                            color: modelData.selected
                                ? (modelData.hwDecode ? "#1D493B" : "#3A2D18")
                                : "#11171E"
                            border.color: modelData.selected
                                ? (modelData.hwDecode ? "#4CD4A4" : "#F5B041")
                                : "#2C3947"
                            border.width: 1

                            Text {
                                id: _varTxt
                                anchors.centerIn: parent
                                text: modelData.label
                                color: modelData.selected
                                    ? (modelData.hwDecode ? "#F0F4F8" : "#FCE2B3")
                                    : "#98A8B8"
                                font.pixelSize: 13
                                font.weight: modelData.selected ? Font.DemiBold : Font.Normal
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    go2rtc.selectCameraVariant(_camCard.gKey, modelData.name)
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    visible: _camCard.camEnabled
                    Layout.fillWidth: true
                    height: 1
                    color: "#223835"
                }

                RowLayout {
                    visible: _camCard.camEnabled
                    Layout.fillWidth: true
                    spacing: 10

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Privacy Blackout: ") + _camCard.maskSummary
                        color: _camCard.maskEnabled ? "#7BE0BC" : "#8A9BAE"
                        font.pixelSize: 13
                        elide: Text.ElideRight
                    }

                    Rectangle {
                        implicitWidth: _maskToggleTxt.implicitWidth + 20
                        implicitHeight: 34
                        radius: 17
                        color: _camCard.maskEnabled ? "#2CA67A" : "#25303C"

                        Text {
                            id: _maskToggleTxt
                            anchors.centerIn: parent
                            text: _camCard.maskEnabled ? qsTr("Mask: ON") : qsTr("Mask: OFF")
                            color: _camCard.maskEnabled ? "#FFFFFF" : "#98A8B8"
                            font.pixelSize: 12
                            font.bold: true
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                maskManager.setEnabled(_camCard.gKey, !_camCard.maskEnabled)
                            }
                        }
                    }

                    Rectangle {
                        implicitWidth: _editMaskTxt.implicitWidth + 22
                        implicitHeight: 34
                        radius: 8
                        color: _editMaskMouse.pressed ? "#23493E" : "#1A2530"
                        border.color: "#3A4B5C"
                        border.width: 1

                        Text {
                            id: _editMaskTxt
                            anchors.centerIn: parent
                            text: qsTr("Edit Mask")
                            color: "#E4ECF4"
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                        }

                        MouseArea {
                            id: _editMaskMouse
                            anchors.fill: parent
                            onClicked: {
                                if (modelData.activeIndex >= 0) {
                                    window.openMaskEditor(localCameraRepeater.count + modelData.activeIndex, _camCard.gKey, modelData.title)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
