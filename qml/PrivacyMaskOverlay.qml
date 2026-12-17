import QtQuick 2.15

Item {
    id: _maskRoot

    property string cameraKey: ""
    property bool peek: false

    readonly property int _rev: maskManager.revision
    readonly property bool maskEnabled: _rev >= 0 && cameraKey.length > 0 && maskManager.isEnabled(cameraKey)
    readonly property bool maskInverted: _rev >= 0 && cameraKey.length > 0 && maskManager.isInverted(cameraKey)
    readonly property var maskZones: (_rev >= 0 && cameraKey.length > 0) ? maskManager.zones(cameraKey) : []
    readonly property color fillCol: peek ? "#78000000" : "#FF000000"

    readonly property var cutout: (maskEnabled && maskInverted && maskZones.length > 0)
        ? maskZones[0]
        : { x: 0, y: 0, w: 1, h: 1 }

    visible: maskEnabled

    Item {
        anchors.fill: parent
        visible: _maskRoot.maskEnabled && _maskRoot.maskInverted

        Rectangle {
            x: 0
            y: 0
            width: parent.width
            height: Math.max(0, Math.round(_maskRoot.cutout.y * parent.height))
            color: _maskRoot.fillCol
        }

        Rectangle {
            x: 0
            y: Math.round((_maskRoot.cutout.y + _maskRoot.cutout.h) * parent.height)
            width: parent.width
            height: Math.max(0, parent.height - y)
            color: _maskRoot.fillCol
        }

        Rectangle {
            x: 0
            y: Math.round(_maskRoot.cutout.y * parent.height)
            width: Math.max(0, Math.round(_maskRoot.cutout.x * parent.width))
            height: Math.max(0, Math.round(_maskRoot.cutout.h * parent.height))
            color: _maskRoot.fillCol
        }

        Rectangle {
            x: Math.round((_maskRoot.cutout.x + _maskRoot.cutout.w) * parent.width)
            y: Math.round(_maskRoot.cutout.y * parent.height)
            width: Math.max(0, parent.width - x)
            height: Math.max(0, Math.round(_maskRoot.cutout.h * parent.height))
            color: _maskRoot.fillCol
        }
    }

    Item {
        anchors.fill: parent
        visible: _maskRoot.maskEnabled && !_maskRoot.maskInverted

        Repeater {
            model: (_maskRoot.maskEnabled && !_maskRoot.maskInverted) ? _maskRoot.maskZones : []

            Rectangle {
                x: Math.round(modelData.x * parent.width)
                y: Math.round(modelData.y * parent.height)
                width: Math.max(0, Math.round(modelData.w * parent.width))
                height: Math.max(0, Math.round(modelData.h * parent.height))
                color: _maskRoot.fillCol
            }
        }
    }
}
