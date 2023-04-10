import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    property int rowHeight: 128
    property int fontSize: 12
    property int comboBoxWidth: 240
    property int comboBoxHeight: 64
    property int sliderWidth: 480
    property int sideMargin: 128
    property int midMargin: 24

    // used for preventing ComboBox and other elements from
    // exceeding the screen height
    property int maxComboBoxPopupHeight: 300

    default property alias rows: _col.children

    ScrollView {
        anchors.fill: parent
        clip: true
        contentWidth: availableWidth

        Column {
            id: _col
            anchors.fill: parent
        }
    }
}
