import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    id: _panel

    property int maxComboBoxPopupHeight: 260
    default property alias rows: _col.children

    Flickable {
        id: _flickable
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: _col.implicitHeight + 40
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
        }

        ColumnLayout {
            id: _col
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: 20
            spacing: 12
        }
    }
}
