import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: _row

    property alias title: _message.text
    property var model: []
    property var selectionTargetValue: ""
    property int maxPopupHeight: 260
    property bool expanded: false
    signal comboBoxValueChanged(var value)

    function itemLabel(item) {
        if (item !== null && typeof item === "object" && item.text !== undefined) {
            return String(item.text)
        }
        return String(item)
    }

    function itemValue(item) {
        if (item !== null && typeof item === "object" && item.value !== undefined) {
            return item.value
        }
        return item
    }

    function selectedLabel() {
        if (model && model.length > 0) {
            for (var i = 0; i < model.length; i++) {
                if (itemValue(model[i]) == selectionTargetValue) {
                    return itemLabel(model[i])
                }
            }
        }
        if (selectionTargetValue !== undefined && selectionTargetValue !== null && String(selectionTargetValue).length > 0) {
            return String(selectionTargetValue)
        }
        return "Not set"
    }

    Layout.fillWidth: true
    implicitHeight: 68 + (expanded ? _listContainer.height + 10 : 0)
    radius: 10
    color: _row.enabled ? "#1B232C" : "#141A21"
    border.color: expanded ? "#2CA67A" : (_row.enabled ? "#283340" : "#1D242C")
    border.width: 1
    opacity: _row.enabled ? 1.0 : 0.55
    clip: true

    Item {
        id: _header
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 68

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            spacing: 16

            Text {
                id: _message
                color: "#F0F4F8"
                font.pixelSize: 20
                font.weight: Font.Medium
                Layout.preferredWidth: 220
                elide: Text.ElideRight
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 44
                radius: 8
                color: "#12181F"
                border.color: _row.expanded ? "#2CA67A" : "#323F4D"
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 14
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: _row.selectedLabel()
                        color: _row.selectedLabel() === "Not set" ? "#7D8B99" : "#F0F4F8"
                        font.pixelSize: 18
                        elide: Text.ElideMiddle
                    }

                    Text {
                        text: _row.expanded ? "\u25B4" : "\u25BE"
                        color: "#8EA0B5"
                        font.pixelSize: 18
                    }
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            enabled: _row.enabled
            onClicked: {
                _row.expanded = !_row.expanded
            }
        }
    }

    Rectangle {
        id: _listContainer
        anchors.top: _header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        height: _row.expanded ? Math.min(_row.maxPopupHeight, Math.max(52, _listView.contentHeight)) : 0
        visible: _row.expanded
        radius: 8
        color: "#12181F"
        border.color: "#283340"
        border.width: 1
        clip: true

        Text {
            anchors.centerIn: parent
            visible: !_row.model || _row.model.length === 0
            text: "No options available"
            color: "#7D8B99"
            font.pixelSize: 17
        }

        ListView {
            id: _listView
            anchors.fill: parent
            model: _row.expanded ? _row.model : []
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
            }

            delegate: Rectangle {
                width: _listView.width
                height: 52
                property bool isSelected: _row.itemValue(modelData) == _row.selectionTargetValue
                color: _itemMouse.pressed ? "#254C3E" : (isSelected ? "#1D3B32" : "transparent")

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16

                    Text {
                        Layout.fillWidth: true
                        text: _row.itemLabel(modelData)
                        color: isSelected ? "#4CD4A4" : "#E4ECF4"
                        font.pixelSize: 18
                        font.weight: isSelected ? Font.DemiBold : Font.Normal
                        elide: Text.ElideMiddle
                    }

                    Text {
                        visible: isSelected
                        text: "\u2713"
                        color: "#4CD4A4"
                        font.pixelSize: 18
                        font.bold: true
                    }
                }

                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 1
                    color: "#1E2833"
                }

                MouseArea {
                    id: _itemMouse
                    anchors.fill: parent
                    onClicked: {
                        _row.comboBoxValueChanged(_row.itemValue(modelData))
                        _row.expanded = false
                    }
                }
            }
        }
    }
}
