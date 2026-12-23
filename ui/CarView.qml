import QtQuick
import QtQuick.Shapes

// A side cutaway. Cabin tint follows measured temperature; the streaks are air
// leaving the dash, colored by whether the coil is heating or cooling.
Item {
    id: v
    property real cabin: 20
    property bool known: true
    property real heater: 0
    property real cooler: 0
    property real fan: 0
    property bool frontOk: true
    property bool rearOk: true
    property string frontText
    property string rearText

    readonly property real s: Math.min(width / 800, height / 330)
    function tint(c) {
        const k = Math.max(-1, Math.min(1, (c - 21) / 16))
        return k < 0 ? Qt.rgba(0.17 - 0.03 * -k, 0.20 + 0.14 * -k, 0.22 + 0.32 * -k, 1)
                     : Qt.rgba(0.17 + 0.42 * k, 0.20 + 0.06 * k, 0.22 - 0.08 * k, 1)
    }

    Item {
        width: 800; height: 330
        anchors.centerIn: parent
        scale: v.s

        Shape {
            anchors.fill: parent
            // Drawn at double size and shrunk, since some browsers lack multisampling.
            layer.enabled: true; layer.smooth: true; layer.textureSize: Qt.size(1600, 660)
            ShapePath {   // body
                fillColor: "#33383C"; strokeColor: "transparent"
                PathSvg { path: "M40 235 C40 196 58 178 112 168 L214 150 C270 92 330 58 432 56 C540 54 606 88 662 144 L738 160 C762 168 768 200 764 238 C763 250 756 254 744 254 L58 254 C46 254 40 248 40 235 Z" }
            }
            ShapePath {   // cabin
                fillColor: v.known ? v.tint(v.cabin) : "#24282B"; strokeColor: "#5A6166"; strokeWidth: 2
                Behavior on fillColor { ColorAnimation { duration: 400 } }
                PathSvg { path: "M236 158 C286 106 342 76 432 74 C524 72 584 100 634 148 L640 214 C640 224 634 230 624 230 L262 230 C246 230 238 222 238 208 Z" }
            }
            ShapePath {   // dash
                fillColor: "#1E2123"; strokeColor: "transparent"
                PathSvg { path: "M237 160 L292 160 C302 160 306 168 302 176 L290 200 L238 204 Z" }
            }
            ShapePath {   // seats
                fillColor: "#1E2123"; strokeColor: "transparent"
                PathSvg { path: "M352 208 L424 204 C430 204 432 200 433 194 L444 128 C446 118 462 118 462 130 L456 212 C455 224 448 230 438 230 L356 230 C344 230 342 210 352 208 Z M502 208 L566 204 C572 204 574 200 575 194 L584 138 C586 128 602 128 602 140 L598 212 C597 224 590 230 580 230 L506 230 C494 230 492 210 502 208 Z" }
            }
        }
        Repeater {   // wheels
            model: [168, 634]
            Rectangle {
                x: modelData - 46; y: 206; width: 92; height: 92; radius: 46; color: "#0F1112"
                border.color: "#16181A"; border.width: 6
                Rectangle { anchors.centerIn: parent; width: 46; height: 46; radius: 23; color: "#4A5054" }
            }
        }
        Repeater {   // air
            model: 26
            Rectangle {
                id: air
                property real phase: (index * 0.618) % 1
                property real lane: (index * 0.7549) % 1
                property real p: (clock.t + phase) % 1
                x: 304 + p * 285
                y: 160 - Math.sin(p * Math.PI * 0.9) * (18 + 40 * lane) + p * 18
                width: 10 + 16 * v.fan; height: 3; radius: 1.5
                color: v.heater > 0 ? "#FFB37A" : v.cooler > 0 ? "#8FD0F5" : "#C9CDCF"
                opacity: v.known && v.fan > 0 ? 0.85 * Math.sin(p * Math.PI) : 0
            }
        }
        FrameAnimation {
            id: clock
            property real t: 0
            running: v.known && v.fan > 0
            onTriggered: t = (t + frameTime * (0.12 + 0.55 * v.fan)) % 1000
        }
        Repeater {   // the two sensors
            model: [{ sx: 392, ok: v.frontOk, txt: v.frontText, who: "Front" }, { sx: 540, ok: v.rearOk, txt: v.rearText, who: "Rear" }]
            Rectangle {
                x: modelData.sx - width / 2; y: 84; width: lab.implicitWidth + 24; height: 28; radius: 8
                color: modelData.ok ? "#CC16181A" : "#D9483B"
                Text { id: lab; anchors.centerIn: parent; text: modelData.who + " " + modelData.txt; color: "#FFFFFF"; font.pixelSize: 15; font.weight: Font.Medium }
            }
        }
    }
}
