import QtQuick 2.15
import QtQuick.Layouts 1.15

Item {
    id: _editor

    property string cameraKey: ""
    property string cameraTitle: ""
    property bool peek: false
    property bool barAtBottom: false
    property int selectedIndex: 0
    property var zones: []

    signal done()

    readonly property int _rev: maskManager.revision
    readonly property bool maskEnabled: _rev >= 0 && cameraKey.length > 0 && maskManager.isEnabled(cameraKey)
    readonly property bool maskInverted: _rev >= 0 && cameraKey.length > 0 && maskManager.isInverted(cameraKey)
    readonly property color accentColor: maskInverted ? "#4CD4A4" : "#FF6B6B"

    function syncFromManager() {
        if (cameraKey.length === 0) {
            zones = []
            return
        }
        var z = maskManager.zones(cameraKey)
        var copy = []
        for (var i = 0; i < z.length; i++) {
            copy.push({ x: z[i].x, y: z[i].y, w: z[i].w, h: z[i].h })
        }
        if (copy.length === 0) {
            copy.push({ x: 0.2, y: 0.2, w: 0.6, h: 0.6 })
        }
        zones = copy
        if (selectedIndex >= zones.length) {
            selectedIndex = Math.max(0, zones.length - 1)
        }
    }

    function commitZones() {
        if (cameraKey.length === 0) {
            return
        }
        maskManager.setZones(cameraKey, zones)
        if (!maskManager.isEnabled(cameraKey)) {
            maskManager.setEnabled(cameraKey, true)
        }
    }

    function updateZone(idx, nx, ny, nw, nh) {
        if (idx < 0 || idx >= zones.length) {
            return
        }
        var minSize = 0.05
        nw = Math.max(minSize, Math.min(1.0, nw))
        nh = Math.max(minSize, Math.min(1.0, nh))
        nx = Math.max(0.0, Math.min(1.0 - nw, nx))
        ny = Math.max(0.0, Math.min(1.0 - nh, ny))

        var updated = zones.slice()
        updated[idx] = { x: nx, y: ny, w: nw, h: nh }
        zones = updated
        commitZones()
    }

    function addZone() {
        var offset = (zones.length % 5) * 0.04
        var updated = zones.slice()
        updated.push({
            x: Math.min(0.6, 0.25 + offset),
            y: Math.min(0.6, 0.25 + offset),
            w: 0.35,
            h: 0.35
        })
        zones = updated
        selectedIndex = zones.length - 1
        commitZones()
    }

    function deleteSelectedZone() {
        if (zones.length === 0 || selectedIndex < 0 || selectedIndex >= zones.length) {
            return
        }
        var updated = zones.slice()
        updated.splice(selectedIndex, 1)
        zones = updated
        selectedIndex = Math.max(0, zones.length - 1)
        maskManager.setZones(cameraKey, zones)
    }

    onVisibleChanged: {
        if (visible) {
            peek = true
            selectedIndex = 0
            syncFromManager()
        } else {
            peek = false
        }
    }

    onCameraKeyChanged: {
        if (visible) {
            selectedIndex = 0
            syncFromManager()
        }
    }

    MouseArea {
        id: _bgCanvas
        anchors.fill: parent
        z: 1

        property bool drawing: false
        property real startX: 0
        property real startY: 0
        property real curX: 0
        property real curY: 0

        onPressed: function(mouse) {
            if (!_editor.maskInverted && _editor.width > 0 && _editor.height > 0) {
                drawing = true
                startX = mouse.x / _editor.width
                startY = mouse.y / _editor.height
                curX = startX
                curY = startY
            }
        }

        onPositionChanged: function(mouse) {
            if (drawing && _editor.width > 0 && _editor.height > 0) {
                curX = Math.max(0, Math.min(1, mouse.x / _editor.width))
                curY = Math.max(0, Math.min(1, mouse.y / _editor.height))
            }
        }

        onReleased: {
            if (drawing) {
                drawing = false
                var x0 = Math.min(startX, curX)
                var y0 = Math.min(startY, curY)
                var w0 = Math.abs(curX - startX)
                var h0 = Math.abs(curY - startY)
                if (w0 >= 0.04 && h0 >= 0.04) {
                    var updated = _editor.zones.slice()
                    updated.push({ x: x0, y: y0, w: w0, h: h0 })
                    _editor.zones = updated
                    _editor.selectedIndex = updated.length - 1
                    _editor.commitZones()
                }
            }
        }

        Rectangle {
            visible: _bgCanvas.drawing
            x: Math.min(_bgCanvas.startX, _bgCanvas.curX) * _editor.width
            y: Math.min(_bgCanvas.startY, _bgCanvas.curY) * _editor.height
            width: Math.abs(_bgCanvas.curX - _bgCanvas.startX) * _editor.width
            height: Math.abs(_bgCanvas.curY - _bgCanvas.startY) * _editor.height
            color: "#33FF6B6B"
            border.color: "#FF6B6B"
            border.width: 2
        }
    }

    Repeater {
        model: _editor.maskInverted ? (_editor.zones.length > 0 ? [_editor.zones[0]] : []) : _editor.zones

        Item {
            id: _zoneItem
            z: _editor.selectedIndex === index ? 10 : 5

            property int zoneIndex: index
            property bool isSelected: _editor.selectedIndex === index

            x: modelData.x * _editor.width
            y: modelData.y * _editor.height
            width: modelData.w * _editor.width
            height: modelData.h * _editor.height

            Rectangle {
                anchors.fill: parent
                color: _editor.maskInverted ? "transparent" : (isSelected ? "#33FF6B6B" : "#22FF6B6B")
                border.color: isSelected ? _editor.accentColor : "#AA98A8B8"
                border.width: isSelected ? 3 : 2
                radius: 2
            }

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.margins: 8
                radius: 6
                color: "#CC0D1218"
                border.color: _editor.accentColor
                border.width: 1
                implicitWidth: _zoneLabel.implicitWidth + 14
                implicitHeight: _zoneLabel.implicitHeight + 8

                Text {
                    id: _zoneLabel
                    anchors.centerIn: parent
                    text: _editor.maskInverted ? qsTr("Visible Area") : (qsTr("Zone ") + (zoneIndex + 1))
                    color: _editor.accentColor
                    font.pixelSize: 13
                    font.bold: true
                }
            }

            MouseArea {
                anchors.fill: parent
                anchors.margins: 18

                property real pressGlobalX: 0
                property real pressGlobalY: 0
                property real origX: 0
                property real origY: 0
                property real origW: 0
                property real origH: 0

                onPressed: function(mouse) {
                    _editor.selectedIndex = _zoneItem.zoneIndex
                    var pt = mapToItem(_editor, mouse.x, mouse.y)
                    pressGlobalX = pt.x
                    pressGlobalY = pt.y
                    var z = _editor.zones[_zoneItem.zoneIndex]
                    origX = z.x
                    origY = z.y
                    origW = z.w
                    origH = z.h
                }

                onPositionChanged: function(mouse) {
                    if (!pressed || _editor.width <= 0 || _editor.height <= 0) {
                        return
                    }
                    var pt = mapToItem(_editor, mouse.x, mouse.y)
                    var dx = (pt.x - pressGlobalX) / _editor.width
                    var dy = (pt.y - pressGlobalY) / _editor.height
                    _editor.updateZone(_zoneItem.zoneIndex, origX + dx, origY + dy, origW, origH)
                }
            }

            Repeater {
                model: [
                    { corner: 0, ax: 0, ay: 0 },
                    { corner: 1, ax: 1, ay: 0 },
                    { corner: 2, ax: 0, ay: 1 },
                    { corner: 3, ax: 1, ay: 1 }
                ]

                Item {
                    id: _handle
                    width: 44
                    height: 44
                    x: modelData.ax * _zoneItem.width - width / 2
                    y: modelData.ay * _zoneItem.height - height / 2
                    z: 15

                    Rectangle {
                        anchors.centerIn: parent
                        width: 22
                        height: 22
                        radius: 11
                        color: _handleMouse.pressed ? "#FFFFFF" : _editor.accentColor
                        border.color: "#0D1218"
                        border.width: 3
                    }

                    MouseArea {
                        id: _handleMouse
                        anchors.fill: parent

                        property real pressGlobalX: 0
                        property real pressGlobalY: 0
                        property real origX: 0
                        property real origY: 0
                        property real origW: 0
                        property real origH: 0

                        onPressed: function(mouse) {
                            _editor.selectedIndex = _zoneItem.zoneIndex
                            var pt = mapToItem(_editor, mouse.x, mouse.y)
                            pressGlobalX = pt.x
                            pressGlobalY = pt.y
                            var z = _editor.zones[_zoneItem.zoneIndex]
                            origX = z.x
                            origY = z.y
                            origW = z.w
                            origH = z.h
                        }

                        onPositionChanged: function(mouse) {
                            if (!pressed || _editor.width <= 0 || _editor.height <= 0) {
                                return
                            }
                            var pt = mapToItem(_editor, mouse.x, mouse.y)
                            var dx = (pt.x - pressGlobalX) / _editor.width
                            var dy = (pt.y - pressGlobalY) / _editor.height
                            var nx = origX
                            var ny = origY
                            var nw = origW
                            var nh = origH
                            var minSize = 0.05

                            if (modelData.ax === 0) {
                                var maxDx = origW - minSize
                                var cdx = Math.max(-origX, Math.min(maxDx, dx))
                                nx = origX + cdx
                                nw = origW - cdx
                            } else {
                                nw = Math.max(minSize, Math.min(1.0 - origX, origW + dx))
                            }

                            if (modelData.ay === 0) {
                                var maxDy = origH - minSize
                                var cdy = Math.max(-origY, Math.min(maxDy, dy))
                                ny = origY + cdy
                                nh = origH - cdy
                            } else {
                                nh = Math.max(minSize, Math.min(1.0 - origY, origH + dy))
                            }

                            _editor.updateZone(_zoneItem.zoneIndex, nx, ny, nw, nh)
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: _toolbar
        z: 25
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: _editor.barAtBottom ? undefined : parent.top
        anchors.bottom: _editor.barAtBottom ? parent.bottom : undefined
        anchors.margins: 14
        height: 62
        radius: 12
        color: "#EB0D1218"
        border.color: "#2C3947"
        border.width: 1

        MouseArea {
            anchors.fill: parent
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 12
            spacing: 8

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1

                Text {
                    text: _editor.cameraTitle + qsTr("  \u00B7  Privacy Mask")
                    color: "#F4F7FA"
                    font.pixelSize: 17
                    font.bold: true
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                Text {
                    text: _editor.maskInverted
                        ? qsTr("Drag box or corners to frame the visible area")
                        : qsTr("Drag corners to resize, or drag empty space to draw a new blackout box")
                    color: "#8A9BAE"
                    font.pixelSize: 12
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }

            Rectangle {
                implicitWidth: _modeTxt.implicitWidth + 22
                implicitHeight: 40
                radius: 8
                color: _editor.maskInverted ? "#1D3B32" : "#3A1E24"
                border.color: _editor.accentColor
                border.width: 1

                Text {
                    id: _modeTxt
                    anchors.centerIn: parent
                    text: _editor.maskInverted ? qsTr("Mask Outside") : qsTr("Mask Inside")
                    color: _editor.accentColor
                    font.pixelSize: 14
                    font.bold: true
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        maskManager.setInverted(_editor.cameraKey, !_editor.maskInverted)
                        _editor.syncFromManager()
                    }
                }
            }

            Rectangle {
                visible: !_editor.maskInverted
                implicitWidth: _addTxt.implicitWidth + 20
                implicitHeight: 40
                radius: 8
                color: "#17202A"
                border.color: "#2C3947"
                border.width: 1

                Text {
                    id: _addTxt
                    anchors.centerIn: parent
                    text: qsTr("+ Zone")
                    color: "#E4ECF4"
                    font.pixelSize: 14
                    font.bold: true
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: _editor.addZone()
                }
            }

            Rectangle {
                visible: !_editor.maskInverted && _editor.zones.length > 0
                implicitWidth: _delTxt.implicitWidth + 20
                implicitHeight: 40
                radius: 8
                color: "#2C181C"
                border.color: "#8A3844"
                border.width: 1

                Text {
                    id: _delTxt
                    anchors.centerIn: parent
                    text: qsTr("Delete")
                    color: "#F08C96"
                    font.pixelSize: 14
                    font.bold: true
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: _editor.deleteSelectedZone()
                }
            }

            Rectangle {
                implicitWidth: _peekTxt.implicitWidth + 20
                implicitHeight: 40
                radius: 8
                color: _editor.peek ? "#1D3B32" : "#17202A"
                border.color: _editor.peek ? "#4CD4A4" : "#2C3947"
                border.width: 1

                Text {
                    id: _peekTxt
                    anchors.centerIn: parent
                    text: _editor.peek ? qsTr("Peek: ON") : qsTr("Peek: OFF")
                    color: _editor.peek ? "#4CD4A4" : "#A7B6C6"
                    font.pixelSize: 14
                    font.bold: true
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: _editor.peek = !_editor.peek
                }
            }

            Rectangle {
                implicitWidth: 40
                implicitHeight: 40
                radius: 8
                color: "#17202A"
                border.color: "#2C3947"
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: _editor.barAtBottom ? "\u2191" : "\u2193"
                    color: "#E4ECF4"
                    font.pixelSize: 18
                    font.bold: true
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: _editor.barAtBottom = !_editor.barAtBottom
                }
            }

            Rectangle {
                implicitWidth: _resetTxt.implicitWidth + 20
                implicitHeight: 40
                radius: 8
                color: "#17202A"
                border.color: "#2C3947"
                border.width: 1

                Text {
                    id: _resetTxt
                    anchors.centerIn: parent
                    text: qsTr("Reset")
                    color: "#A7B6C6"
                    font.pixelSize: 14
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        maskManager.resetCamera(_editor.cameraKey)
                        _editor.syncFromManager()
                    }
                }
            }

            Rectangle {
                implicitWidth: _doneTxt.implicitWidth + 26
                implicitHeight: 40
                radius: 8
                color: "#2CA67A"

                Text {
                    id: _doneTxt
                    anchors.centerIn: parent
                    text: qsTr("Done")
                    color: "#FFFFFF"
                    font.pixelSize: 15
                    font.bold: true
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        _editor.peek = false
                        _editor.done()
                    }
                }
            }
        }
    }
}
