import QtQuick
import QtQuick.Layouts

Window {
    id: w
    width: 1200; height: 740
    minimumWidth: 320; minimumHeight: 220
    visible: true
    color: "#16181A"
    title: "Cabin Fever"
    property bool engineering: false

    readonly property bool live: !climate.stale
    readonly property var temps: [climate.front, climate.rear].filter(t => t !== undefined && t !== null)
    readonly property real cabin: temps.length ? temps.reduce((a, b) => a + b, 0) / temps.length : 21
    readonly property bool known: live && temps.length > 0
    readonly property bool faulted: live && climate.state === "Fault"
    readonly property color accent: climate.heater > 0 ? "#FFB37A" : climate.cooler > 0 ? "#8FD0F5" : "#E9E4DA"

    function show(t) { return !live ? "unknown" : t === undefined || t === null ? "not answering" : t.toFixed(1) + "°" }
    function headline() {
        if (!climate.everHeard) return "Waiting for the car. Start climate_node."
        if (!live) return "Lost contact with the climate system " + climate.age.toFixed(0) + " s ago. Temperatures are hidden because they may be wrong."
        switch (climate.fault) {
            case "SensorLost": return "A cabin temperature sensor stopped answering. Heating and cooling are off."
            case "SensorMismatch": return "The two cabin sensors disagree, so neither can be trusted. Heating and cooling are off."
            case "CommandLost": return "The climate system lost contact with this screen and shut itself down."
        }
        return ""
    }
    function stateText() {
        if (!live) return "No signal"
        switch (climate.state) {
            case "Off": return "Off"
            case "Preconditioning": return "Getting the cabin ready"
            case "Heating": return "Heating to " + climate.setpoint.toFixed(1) + "°"
            case "Cooling": return "Cooling to " + climate.setpoint.toFixed(1) + "°"
            case "Holding": return "Comfortable"
        }
        return "Stopped for safety"
    }
    Timer { interval: 250; running: true; repeat: true; onTriggered: history.add(w.known ? w.cabin : null, climate.setpoint) }

    // Below its comfortable size the whole screen shrinks instead of clipping,
    // so it still works in a small browser window.
    Item {
        readonly property real k: Math.min(1, w.width / 1190, w.height / 740)
        width: w.width / k; height: w.height / k
        scale: k; transformOrigin: Item.TopLeft
        Rectangle {
            id: modeBar
            width: parent.width; height: 42; color: "#111A23"
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 16; spacing: 12
                Text { text: "CABIN FEVER"; color: "#DAE7EF"; font.pixelSize: 13; font.weight: Font.Medium }
                Item { Layout.fillWidth: true }
                PillButton { label: "Driver"; on: !w.engineering; implicitHeight: 32; onTapped: w.engineering = false }
                PillButton { label: "Engineer"; on: w.engineering; onColor: "#62D9E9"; implicitHeight: 32; onTapped: w.engineering = true }
                Item { Layout.fillWidth: true }
                Text { text: w.live ? "●  LINK LIVE" : "●  NO SIGNAL"; color: w.live ? "#6ED6A4" : "#FF817A"; font.pixelSize: 12 }
            }
        }
        EngineerView { anchors.top: modeBar.bottom; anchors.bottom: parent.bottom; width: parent.width; visible: w.engineering; client: climate }
        RowLayout {
        anchors.top: modeBar.bottom; anchors.bottom: parent.bottom; width: parent.width
        visible: !w.engineering
        spacing: 0

        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 32
            spacing: 16

            RowLayout {
                Layout.fillWidth: true
                spacing: 20
                Text {
                    text: w.known ? w.cabin.toFixed(1) + "°" : "?"
                    color: w.known ? "#FFFFFF" : "#A9AFB3"
                    font.pixelSize: 84; font.weight: Font.Light
                    Layout.preferredWidth: 220
                }
                Text { text: w.stateText(); color: w.live ? w.accent : "#A9AFB3"; font.pixelSize: 26; Layout.fillWidth: true; elide: Text.ElideRight }
            }

            CarView {
                Layout.fillWidth: true; Layout.fillHeight: true
                cabin: w.cabin; known: w.known
                heater: climate.heater; cooler: climate.cooler; fan: climate.fan
                frontOk: !w.live || w.show(climate.front) !== "not answering"
                rearOk: !w.live || w.show(climate.rear) !== "not answering"
                frontText: w.show(climate.front); rearText: w.show(climate.rear)
            }

            Rectangle {   // the space is always reserved so nothing jumps
                Layout.fillWidth: true; Layout.preferredHeight: 72
                radius: 10
                color: w.headline() === "" ? "transparent" : w.live ? "#A8342A" : "#4A4130"
                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 20; anchors.rightMargin: 10; spacing: 16
                    visible: w.headline() !== ""
                    Text { text: w.headline(); color: "#FFFFFF"; font.pixelSize: 17; wrapMode: Text.WordWrap; Layout.fillWidth: true; Accessible.role: Accessible.AlertMessage; Accessible.name: text }
                    PillButton { visible: w.faulted; label: "Clear"; on: true; onColor: "#FFFFFF"; onTapped: climate.clearFault() }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                PillButton { label: climate.power ? "Climate on" : "Climate off"; on: climate.power; Layout.preferredWidth: 140; onTapped: climate.power = !climate.power }
                PillButton { label: "Precondition"; on: climate.precondition; onTapped: climate.precondition = !climate.precondition }
                Item { Layout.fillWidth: true }
                PillButton { label: "−"; Accessible.name: "Cooler"; onTapped: climate.setpoint -= 0.5 }
                Text { text: climate.setpoint.toFixed(1) + "°"; color: "#FFFFFF"; font.pixelSize: 26; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: 76 }
                PillButton { label: "+"; Accessible.name: "Warmer"; onTapped: climate.setpoint += 0.5 }
                Item { Layout.fillWidth: true }
                Text { text: "Fan"; color: "#A9AFB3"; font.pixelSize: 17 }
                Row {
                    spacing: 5
                    Repeater {
                        model: 5
                        Rectangle {
                            width: 30; height: 52; radius: 6; color: "transparent"
                            Rectangle { anchors.bottom: parent.bottom; anchors.bottomMargin: 6; width: parent.width; height: 12 + index * 7; radius: 5; color: index < climate.fanLevel ? "#E9E4DA" : "#2A2E31" }
                            Accessible.role: Accessible.Button; Accessible.name: "Fan " + (index + 1)
                            MouseArea { anchors.fill: parent; onClicked: climate.fanLevel = index + 1 }
                        }
                    }
                }
            }
        }

        Rectangle {
            Layout.preferredWidth: 300; Layout.fillHeight: true
            color: "#1E2123"
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 24; spacing: 8
                Text { text: "Break things"; color: "#FFFFFF"; font.pixelSize: 22; font.weight: Font.Medium; Layout.bottomMargin: 6 }
                PillButton { Layout.fillWidth: true; implicitHeight: 44; label: climate.frontUnplugged ? "Plug front sensor in" : "Unplug front sensor"; on: climate.frontUnplugged; onColor: "#F2C14E"; onTapped: climate.frontUnplugged = !climate.frontUnplugged }
                PillButton { Layout.fillWidth: true; implicitHeight: 44; label: climate.rearUnplugged ? "Plug rear sensor in" : "Unplug rear sensor"; on: climate.rearUnplugged; onColor: "#F2C14E"; onTapped: climate.rearUnplugged = !climate.rearUnplugged }
                PillButton { Layout.fillWidth: true; implicitHeight: 44; label: climate.rearDrifting ? "Fix rear sensor" : "Make rear sensor lie"; on: climate.rearDrifting; onColor: "#F2C14E"; onTapped: climate.rearDrifting = !climate.rearDrifting }
                PillButton { Layout.fillWidth: true; implicitHeight: 44; label: climate.busCut ? "Reconnect CAN bus" : "Cut CAN bus"; on: climate.busCut; onColor: "#F2C14E"; onTapped: climate.busCut = !climate.busCut }
                Text { text: "Weather"; color: "#A9AFB3"; font.pixelSize: 15; Layout.topMargin: 10 }
                RowLayout {
                    Layout.fillWidth: true; spacing: 6
                    Repeater {
                        model: [-15, 5, 38]
                        PillButton { Layout.fillWidth: true; Layout.preferredWidth: 60; implicitHeight: 44; label: modelData + "°"; on: climate.outside === modelData; onTapped: climate.outside = modelData }
                    }
                }
                Text { text: "Cabin against target, last 60 s"; color: "#A9AFB3"; font.pixelSize: 15; Layout.topMargin: 10 }
                History { id: history; Layout.fillWidth: true; Layout.fillHeight: true }
                PillButton { Layout.fillWidth: true; implicitHeight: 44; label: "Run 1,000 random drives"; onTapped: climate.runCrashTest() }
                Text { text: climate.crashResult || "Hunts for a drive that breaks a safety rule"; color: climate.crashResult.startsWith("Drive ") ? "#FF9A8F" : "#A9AFB3"; font.pixelSize: 14; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                Text { text: w.live && climate.roundTripMs > 0 ? "Screen to controller and back: " + climate.roundTripMs.toFixed(0) + " ms" : "Screen to controller and back: no reply"; color: "#A9AFB3"; font.pixelSize: 14 }
            }
        }
    }
}
}
