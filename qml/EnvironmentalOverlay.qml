import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

import SensorTypes 1.0

Row {
    spacing: 24
    height: parent.height
    anchors.rightMargin: 32

    property bool valid: true
    property bool showHeater: true
    property bool showLight: true

    property int temperature: 0
    property int humidity: 0

    property int temperatureState
    property int humidityState
    property int heaterPowerState
    property int lightPowerState
    property int humidifierState

    property int environmentalFontSize
    property int symbolFontSize: 40

    function textColorForState(state) {
        if (!valid) {
            return "red"
        }

        switch (state) {
            case SensorTypes.State.Normal: {
                return "white";
            }
            case SensorTypes.State.Unknown:
            case SensorTypes.State.Missing:
            case SensorTypes.State.Low:
            case SensorTypes.State.High: {
                return "red";
            }
        }
        return "white";
    }

    function symbolColorForState(state) {
        if (!valid) {
            return "red"
        }

        switch (state) {
            case SensorTypes.State.Normal: {
                return "green";
            }
            case SensorTypes.State.Unknown:
            case SensorTypes.State.Missing:
            case SensorTypes.State.Low:
            case SensorTypes.State.High: {
                return "red";
            }
        }
        return "green";
    }

    FontLoader {
        id: phosphorFont
        source: "qrc:/fonts/Phosphor.ttf" // Or "fonts/Phosphor.ttf" if not using Qt resources
    }

    Text {
        id: lightOverlay
        color: symbolColorForState(lightPowerState)
        font.bold: true
        font.pixelSize: symbolFontSize
        font.family: phosphorFont.name
        style: Text.Outline
        styleColor: color
        height: parent.height
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        text: "\uEE2E"
        visible: showLight
        y: (parent.height - height) / 2 + 6
    }

    Text {
        id: heaterOverlay
        color: symbolColorForState(heaterPowerState)
        font.bold: true
        font.pixelSize: symbolFontSize
        font.family: "Symbola"
        style: Text.Outline
        styleColor: color
        height: parent.height
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        text: "♨️"
        visible: showHeater
    }

    Text {
        id: humidifierOverlay
        color: symbolColorForState(humidifierState)
        font.bold: true
        font.pixelSize: symbolFontSize
        font.family: "Symbola"
        style: Text.Outline
        styleColor: color
        height: parent.height
        width: 0
        visible: false
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        text: "🌧"
    }

    Text {
        id: uvOverlay
        color: "green" //textColorForState(uvState)
        font.bold: true
        font.pixelSize: environmentalFontSize
        font.family: "Helvetica"
        style: Text.Raised
        styleColor: color
        height: parent.height
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        text: "UV"
        visible: false
    }

    Item {
        width: 2
        height: parent.height
    }

    Text {
        id: tempOverlay
        color: textColorForState(temperatureState)
        font.family: "Helvetica"
        font.bold: true
        font.pixelSize: environmentalFontSize
        style: Text.Raised
        styleColor: color
        height: parent.height
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter

        text: `${temperature}°F`
    }

    Text {
        id: humidityOverlay
        color: textColorForState(humidityState)
        font.family: "Helvetica"
        font.bold: true
        font.pixelSize: environmentalFontSize
        style: Text.Raised
        styleColor: color
        height: parent.height
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter

        text: `${humidity}%`
    }
}

