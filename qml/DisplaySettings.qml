import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

import ReTerminal 1.0

SettingsPanel {
    id: _displayPanel
    property string iconFontFamily: ""

    function wifiBars(rssi) {
        if (rssi === 0 || rssi < -85) return 0
        if (rssi < -75) return 1
        if (rssi < -67) return 2
        if (rssi < -55) return 3
        return 4
    }

    function wifiColor(bars) {
        if (bars >= 3) return "#4CD4A4"
        if (bars === 2) return "#F5B041"
        return "#E76F6F"
    }

    function wifiLabel(bars) {
        if (bars === 4) return qsTr("Excellent")
        if (bars === 3) return qsTr("Good")
        if (bars === 2) return qsTr("Fair")
        if (bars === 1) return qsTr("Weak")
        return qsTr("No signal")
    }

    function luxLabel(lux) {
        if (lux >= 500) return qsTr("Bright")
        if (lux >= 100) return qsTr("Indoor")
        if (lux >= 20) return qsTr("Dim")
        return qsTr("Dark")
    }

    SliderRow {
        title: qsTr("Backlight")
        min: 1
        max: 255
        stepSize: 1
        decimals: 0
        sliderTargetValue: reTerminal.backlightLevel

        onSliderValueChanged: {
            reTerminal.backlightLevel = value
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 12
        rowSpacing: 12

        StatusTile {
            title: qsTr("Ambient Light")
            subtitle: _displayPanel.luxLabel(reTerminal.lux)
            valueText: reTerminal.lux + " lux"
            iconGlyph: "\uE472"
            iconFontFamily: _displayPanel.iconFontFamily
            accentColor: "#F5C451"
        }

        StatusTile {
            property int bars: _displayPanel.wifiBars(reTerminal.wifiRSSI)
            title: qsTr("WiFi Signal")
            subtitle: reTerminal.wifiRSSI + " dBm  \u00B7  " + _displayPanel.wifiLabel(bars)
            iconGlyph: "\uE4EA"
            iconFontFamily: _displayPanel.iconFontFamily
            accentColor: _displayPanel.wifiColor(bars)
            showSignalBars: true
            signalBars: bars
        }
    }

    Text {
        Layout.fillWidth: true
        Layout.topMargin: 8
        text: qsTr("HUD OVERLAYS")
        color: "#7D8B99"
        font.pixelSize: 13
        font.bold: true
        font.letterSpacing: 1.2
    }

    GridLayout {
        Layout.fillWidth: true
        columns: 3
        columnSpacing: 12
        rowSpacing: 12

        ToggleTile {
            title: qsTr("Time")
            subtitle: qsTr("Clock overlay")
            iconGlyph: "\uE19A"
            iconFontFamily: _displayPanel.iconFontFamily
            checked: settings.showTimeOverlay

            onToggled: {
                settings.showTimeOverlay = value
            }
        }

        ToggleTile {
            title: qsTr("Environment")
            subtitle: qsTr("Temp, RH & power")
            iconGlyph: "\uE5C6"
            iconFontFamily: _displayPanel.iconFontFamily
            checked: settings.showEnvironmentalOverlay

            onToggled: {
                settings.showEnvironmentalOverlay = value
            }
        }

        ToggleTile {
            title: qsTr("Stats")
            subtitle: qsTr("Camera FPS HUD")
            iconGlyph: "\uE628"
            iconFontFamily: _displayPanel.iconFontFamily
            checked: settings.showStatsOverlay

            onToggled: {
                settings.showStatsOverlay = value
            }
        }
    }
}
