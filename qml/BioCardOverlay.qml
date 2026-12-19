import QtQuick
import QtQuick.Layouts

Item {
    id: bioRoot

    property bool active: false
    property string corner: "bottom-right" // top-left | top-right | mid-left | mid-right | bottom-left | bottom-right
    property int cadenceMinutes: 10        // 0 = Always On (cycles every showSeconds)
    property int showSeconds: 20
    property var slides: []
    property int bottomOffset: 0
    property real customMidY: -1
    property real customMidH: -1

    property int slideIndex: 0
    property bool cycleShowing: true
    property real cycleProgress: 0.0
    property int tickElapsedSec: 0

    readonly property bool isMid: corner === "mid-left" || corner === "mid-right"
    readonly property real naturalHeight: Math.max(136, col.implicitHeight + 48)

    readonly property var validSlides: {
        var arr = slides || []
        var out = []
        for (var i = 0; i < arr.length; ++i) {
            var s = arr[i]
            if (s && ((s.title && String(s.title).trim().length > 0) || (s.body && String(s.body).trim().length > 0))) {
                out.push(s)
            }
        }
        return out
    }

    readonly property var currentSlide: validSlides.length > 0
        ? validSlides[slideIndex % validSlides.length]
        : ({ kicker: "", title: "", body: "" })

    readonly property bool shouldShow: active && validSlides.length > 0 && (cadenceMinutes <= 0 || cycleShowing)

    function resetCycleProgress() {
        if (typeof progressBarBehavior !== "undefined" && progressBarBehavior) {
            progressBarBehavior.enabled = false
        }
        cycleProgress = 0.0
    }

    onActiveChanged: {
        if (active) {
            slideIndex = 0
            cycleShowing = true
            tickElapsedSec = 0
            resetCycleProgress()
        }
    }
    onCadenceMinutesChanged: {
        cycleShowing = true
        tickElapsedSec = 0
        resetCycleProgress()
    }

    Timer {
        interval: 1000
        repeat: true
        running: bioRoot.active && bioRoot.validSlides.length > 0
        onTriggered: {
            var showDur = Math.max(5, bioRoot.showSeconds)
            bioRoot.tickElapsedSec += 1
            if (bioRoot.cadenceMinutes <= 0) {
                bioRoot.cycleShowing = true
                if (bioRoot.tickElapsedSec >= showDur) {
                    bioRoot.tickElapsedSec = 0
                    bioRoot.resetCycleProgress()
                    if (bioRoot.validSlides.length > 1) {
                        bioRoot.slideIndex = (bioRoot.slideIndex + 1) % bioRoot.validSlides.length
                    }
                } else {
                    progressBarBehavior.enabled = true
                    bioRoot.cycleProgress = Math.min(1.0, bioRoot.tickElapsedSec / showDur)
                }
            } else {
                var periodSec = Math.max(showDur + 5, bioRoot.cadenceMinutes * 60)
                if (bioRoot.cycleShowing) {
                    if (bioRoot.tickElapsedSec >= showDur) {
                        bioRoot.cycleShowing = false
                    } else {
                        progressBarBehavior.enabled = true
                        bioRoot.cycleProgress = Math.min(1.0, bioRoot.tickElapsedSec / showDur)
                    }
                }
                if (bioRoot.tickElapsedSec >= periodSec) {
                    bioRoot.tickElapsedSec = 0
                    bioRoot.resetCycleProgress()
                    bioRoot.cycleShowing = true
                    if (bioRoot.validSlides.length > 1) {
                        bioRoot.slideIndex = (bioRoot.slideIndex + 1) % bioRoot.validSlides.length
                    }
                }
            }
        }
    }

    readonly property int edgeMargin: 32
    readonly property real parentW: parent ? parent.width : 1920
    readonly property real parentH: parent ? parent.height : 1080

    width: 545
    height: (isMid && customMidH > 0) ? Math.round(customMidH) : Math.round(naturalHeight)

    x: (corner === "top-left" || corner === "mid-left" || corner === "bottom-left")
        ? edgeMargin
        : Math.round(parentW - width - edgeMargin)
    y: {
        if (corner === "top-left" || corner === "top-right") return edgeMargin
        if (isMid) {
            return customMidY >= 0 ? Math.round(customMidY) : Math.round((parentH - bottomOffset - height) * 0.5)
        }
        return Math.round(parentH - height - edgeMargin - bottomOffset)
    }

    visible: opacity > 0.01
    opacity: shouldShow ? 1.0 : 0.0

    Behavior on opacity { NumberAnimation { duration: 320; easing.type: Easing.OutCubic } }
    Behavior on x { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on y { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    Behavior on height { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }

    // Soft drop shadow matching PlcCornerHud
    Rectangle {
        anchors.fill: card
        anchors.topMargin: 10
        anchors.bottomMargin: -10
        radius: card.radius + 4
        color: "#48000000"
    }

    Rectangle {
        id: card
        width: parent.width
        height: bioRoot.height
        radius: 25
        color: "#C20B0F17"
        border.color: "#22FFFFFF"
        border.width: 2
        clip: true

        ColumnLayout {
            id: col
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: (bioRoot.isMid && bioRoot.customMidH > 0) ? parent.bottom : undefined
            anchors.leftMargin: 22
            anchors.rightMargin: 22
            anchors.topMargin: 18
            anchors.bottomMargin: 26
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Rectangle {
                    width: 10
                    height: 10
                    radius: 5
                    color: bioRoot.currentSlide.live ? "#38BDF8" : "#34D399"
                }

                Text {
                    Layout.fillWidth: true
                    text: String(bioRoot.currentSlide.kicker || "SULCATA FACT").toUpperCase()
                    color: bioRoot.currentSlide.live ? "#7DD3FC" : "#6EE7B7"
                    font.pixelSize: 24
                    font.weight: Font.Bold
                    font.letterSpacing: 1.2
                    elide: Text.ElideRight
                }

                Row {
                    visible: bioRoot.validSlides.length > 1 && bioRoot.validSlides.length <= 10
                    spacing: 6
                    Repeater {
                        model: bioRoot.validSlides.length <= 10 ? bioRoot.validSlides.length : 0
                        Rectangle {
                            required property int index
                            width: index === (bioRoot.slideIndex % Math.max(1, bioRoot.validSlides.length)) ? 16 : 6
                            height: 6
                            radius: 3
                            color: index === (bioRoot.slideIndex % Math.max(1, bioRoot.validSlides.length)) ? "#34D399" : "#40FFFFFF"
                            Behavior on width { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
                        }
                    }
                }

                Text {
                    visible: bioRoot.validSlides.length > 10
                    text: ((bioRoot.slideIndex % Math.max(1, bioRoot.validSlides.length)) + 1) + " / " + bioRoot.validSlides.length
                    color: "#94A3B8"
                    font.pixelSize: 19
                    font.weight: Font.DemiBold
                }
            }

            Text {
                Layout.fillWidth: true
                visible: String(bioRoot.currentSlide.title || "").length > 0
                text: String(bioRoot.currentSlide.title || "")
                color: "#FFFFFF"
                font.pixelSize: 32
                font.weight: Font.Bold
                wrapMode: Text.WordWrap
                maximumLineCount: 2
                elide: Text.ElideRight
                lineHeight: 1.12
            }

            Text {
                Layout.fillWidth: true
                Layout.fillHeight: bioRoot.isMid && bioRoot.customMidH > 0
                visible: String(bioRoot.currentSlide.body || "").length > 0
                text: String(bioRoot.currentSlide.body || "")
                color: "#CBD5E1"
                font.pixelSize: 28
                font.weight: Font.Normal
                wrapMode: Text.WordWrap
                elide: Text.ElideRight
                lineHeight: 1.22
            }
        }

        // Subtle pill progress bar tucked cleanly inside the rounded card bottom
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: 22
            anchors.rightMargin: 22
            anchors.bottomMargin: 12
            height: 4
            radius: 2
            color: "#1AFFFFFF"

            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: Math.round(parent.width * bioRoot.cycleProgress)
                radius: 2
                color: bioRoot.currentSlide.live ? "#B838BDF8" : "#B834D399"
                Behavior on width {
                    id: progressBarBehavior
                    NumberAnimation { duration: 950; easing.type: Easing.Linear }
                }
            }
        }
    }
}
