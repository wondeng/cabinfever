import QtQuick
import QtQuick.Layouts

// Diagnostics for the screen endpoint, not a promiscuous CAN bus analyzer.
Item {
    id: eng
    required property var client
    readonly property color bg: "#101820"
    readonly property color panel: "#17232D"
    readonly property color line: "#30414E"
    readonly property color ink: "#DAE7EF"
    readonly property color dim: "#8FA6B6"
    readonly property color cyan: "#62D9E9"
    readonly property color amber: "#F6B65F"
    readonly property color red: "#FF817A"
    readonly property color green: "#6ED6A4"
    readonly property bool live: !client.stale
    readonly property bool frontValid: live && client.front !== undefined && client.front !== null
    readonly property bool rearValid: live && client.rear !== undefined && client.rear !== null
    readonly property bool known: frontValid || rearValid
    readonly property real cabin: frontValid && rearValid ? (client.front + client.rear) / 2 : frontValid ? client.front : rearValid ? client.rear : 21
    property var frames: []
    property var stats: ({tx: 0, rx: 0, ignored: 0})
    property var samples: []
    property var events: []
    property string lastState: ""
    property string lastFault: ""
    property var selected: null
    property bool frozen: false
    property string filter: "ALL"
    readonly property var filtered: frames.filter(f => filter === "ALL" || f.direction === filter || f.type === filter)
    function temp(value, valid) { return valid ? Number(value).toFixed(1) + "°" : "—" }
    function event(message, severe) {
        events = [{time: client.elapsedSeconds, message: message, severe: severe}].concat(events).slice(0, 40)
    }
    function refresh() {
        const now = client.elapsedSeconds
        const newState = live ? client.state : "NO SIGNAL"
        const newFault = live ? client.fault : ""
        if (newState !== lastState || newFault !== lastFault) {
            event(newState + (newFault && newFault !== "None" ? " / " + newFault : ""), !live || newState === "Fault")
            lastState = newState
            lastFault = newFault
        }
        samples.push({t: now, front: frontValid ? client.front : null,
            rear: rearValid ? client.rear : null, target: client.setpoint,
            coil: client.outputsLive ? client.coil : null})
        while (samples.length && samples[0].t < now - 60) samples.shift()
        if (samples.length > 251) samples.shift()
        if (visible) plot.requestPaint()
        if (!frozen && visible) {
            frames = client.traceSnapshot()
            stats = client.traceStats()
        }
    }
    Timer { interval: 250; running: true; repeat: true; onTriggered: eng.refresh() }

    component Panel: Rectangle {
        color: eng.panel; radius: 5; border.color: eng.line; border.width: 1
    }
    component Label: Text {
        color: eng.dim; font.pixelSize: 11; font.weight: Font.Medium
    }
    component Value: Text {
        color: eng.ink; font.pixelSize: 14; font.family: "monospace"
    }
    component Key: Rectangle {
        id: key
        property string label
        property bool active: false
        signal clicked()
        implicitWidth: Math.max(50, keyText.implicitWidth + 18); implicitHeight: 29
        radius: 3; color: active ? "#254A56" : mouse.pressed ? "#293E4D" : "#1B2C38"
        border.color: active ? eng.cyan : activeFocus ? eng.ink : eng.line
        activeFocusOnTab: true
        Accessible.role: Accessible.Button; Accessible.name: label
        Accessible.onPressAction: clicked()
        Keys.onSpacePressed: clicked()
        Keys.onReturnPressed: clicked()
        Text { id: keyText; anchors.centerIn: parent; text: key.label; color: key.active ? eng.cyan : eng.ink; font.pixelSize: 11; font.weight: Font.Medium }
        MouseArea { id: mouse; anchors.fill: parent; onClicked: key.clicked() }
    }
    component Gauge: Item {
        id: gauge
        required property string title
        required property real fraction
        required property color tint
        property bool valid: eng.client.outputsLive
        Canvas {
            id: arc
            anchors.fill: parent
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onPaint: {
                const g = getContext("2d")
                g.reset()
                const x = width / 2, y = height * 0.53, r = Math.min(width * 0.34, height * 0.40)
                const a = Math.PI * 0.78, span = Math.PI * 1.44
                g.lineWidth = 9; g.lineCap = "round"
                g.beginPath(); g.strokeStyle = "#30414E"; g.arc(x,y,r,a,a+span); g.stroke()
                if (gauge.valid && gauge.fraction > 0) {
                    g.beginPath(); g.strokeStyle = gauge.tint
                    g.arc(x,y,r,a,a+span*Math.max(0,Math.min(1,gauge.fraction))); g.stroke()
                }
                g.lineWidth = 1; g.strokeStyle = "#8193A1"
                for (let i=0; i<=10; ++i) {
                    const t=a+span*i/10
                    g.beginPath()
                    g.moveTo(x+Math.cos(t)*(r-11),y+Math.sin(t)*(r-11))
                    g.lineTo(x+Math.cos(t)*(r-16),y+Math.sin(t)*(r-16)); g.stroke()
                }
            }
        }
        onFractionChanged: arc.requestPaint()
        onValidChanged: arc.requestPaint()
        Text { anchors.horizontalCenter: parent.horizontalCenter; y: parent.height * 0.43; text: gauge.valid ? Math.round(gauge.fraction*100) + "%" : "—"; color: gauge.valid ? gauge.tint : eng.dim; font.pixelSize: 25; font.weight: Font.Medium }
        Label { anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: 5; text: gauge.title }
    }

    Rectangle { anchors.fill: parent; color: eng.bg }
    RowLayout {
        anchors.fill: parent; anchors.margins: 12; spacing: 10

        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 10

            Panel {
                Layout.fillWidth: true; Layout.preferredHeight: 152
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 10; spacing: 1
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "HVAC / ACTUATOR OUTPUTS" }
                        Item { Layout.fillWidth: true }
                        Label { text: eng.client.outputsLive ? "OUTPUT FRAME LIVE" : "OUTPUT UNAVAILABLE"; color: eng.client.outputsLive ? eng.green : eng.red }
                    }
                    RowLayout {
                        Layout.fillWidth: true; Layout.fillHeight: true; spacing: 10
                        Gauge { Layout.fillWidth: true; Layout.fillHeight: true; title: "HEATER"; fraction: eng.client.heater; tint: eng.amber }
                        Gauge { Layout.fillWidth: true; Layout.fillHeight: true; title: "COOLER"; fraction: eng.client.cooler; tint: eng.cyan }
                        Gauge { Layout.fillWidth: true; Layout.fillHeight: true; title: "BLOWER"; fraction: eng.client.fan; tint: eng.green }
                        Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: eng.line }
                        ColumnLayout {
                            Layout.preferredWidth: 151; spacing: 5
                            Label { text: "CONTROLLER STATE" }
                            Text { Layout.fillWidth: true; text: eng.live ? eng.client.state.toUpperCase() : "NO SIGNAL"; color: !eng.live || eng.client.state === "Fault" ? eng.red : eng.green; font.pixelSize: 17; font.weight: Font.Medium; elide: Text.ElideRight }
                            Label { text: "COIL TEMPERATURE" }
                            Value { text: eng.temp(eng.client.coil, eng.client.outputsLive); font.pixelSize: 23 }
                            Label { text: "Status age: " + (eng.client.everHeard ? Math.round(eng.client.age * 1000) + " ms" : "—") }
                        }
                    }
                }
            }

            Panel {
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 175
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 10; spacing: 4
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "THERMAL SIGNALS / 60 S" }
                        Item { Layout.fillWidth: true }
                        Label { text: "FRONT"; color: eng.cyan }
                        Label { text: "REAR"; color: eng.amber }
                        Label { text: "COIL"; color: eng.green }
                        Label { text: "TARGET"; color: "#CCD3E8" }
                    }
                    Canvas {
                        id: plot
                        Layout.fillWidth: true; Layout.fillHeight: true
                        onWidthChanged: requestPaint()
                        onHeightChanged: requestPaint()
                        onPaint: {
                            const g = getContext("2d"); g.reset()
                            const left=36, right=width-6, top=6, bottom=height-18
                            if (right <= left || bottom <= top) return
                            let lo=eng.client.setpoint-2, hi=eng.client.setpoint+2
                            const keys=["front","rear","coil","target"]
                            for (const p of eng.samples)
                                for (const k of keys)
                                    if (p[k] !== null) { lo=Math.min(lo,p[k]); hi=Math.max(hi,p[k]) }
                            lo=Math.floor(lo/5)*5; hi=Math.ceil(hi/5)*5
                            if (hi===lo) hi=lo+5
                            const end=eng.client.elapsedSeconds
                            const x=t=>left+(right-left)*(t-end+60)/60
                            const y=v=>bottom-(bottom-top)*(v-lo)/(hi-lo)
                            g.font="10px monospace"; g.fillStyle=eng.dim; g.strokeStyle=eng.line; g.lineWidth=1
                            for(let i=0;i<=4;++i){
                                const v=lo+(hi-lo)*i/4, yy=y(v)
                                g.beginPath(); g.moveTo(left,yy); g.lineTo(right,yy); g.stroke()
                                g.fillText(v.toFixed(0)+"°",0,yy+4)
                            }
                            for(let i=0;i<=6;++i){
                                const xx=left+(right-left)*i/6
                                g.beginPath(); g.moveTo(xx,top); g.lineTo(xx,bottom); g.stroke()
                                g.fillText(i===6?"NOW":String(-60+i*10)+"s",Math.min(xx,right-24),height-3)
                            }
                            g.save(); g.beginPath(); g.rect(left,top,right-left,bottom-top); g.clip()
                            const colors=[eng.cyan,eng.amber,eng.green,"#CCD3E8"]
                            keys.forEach((k,index)=>{
                                g.beginPath(); g.strokeStyle=colors[index]; g.lineWidth=k==="target"?1:2
                                let pen=false, previous=0
                                for(const p of eng.samples){
                                    if(p[k]===null){pen=false;continue}
                                    if(pen && p.t-previous<=1) g.lineTo(x(p.t),y(p[k]))
                                    else g.moveTo(x(p.t),y(p[k]))
                                    pen=true; previous=p.t
                                }
                                g.stroke()
                            })
                            g.restore()
                        }
                    }
                }
            }

            Panel {
                Layout.fillWidth: true; Layout.preferredHeight: 245
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 10; spacing: 5
                    RowLayout {
                        Layout.fillWidth: true; spacing: 5
                        Label { text: "CAN TRACE" }
                        Item { Layout.fillWidth: true }
                        Label { text: "TX " + eng.stats.tx + "  RX " + eng.stats.rx + "  IGNORED " + eng.stats.ignored }
                        Key { label: eng.frozen ? "Resume" : "Freeze"; active: eng.frozen; onClicked: { eng.frozen = !eng.frozen; if (!eng.frozen) { eng.selected=null; eng.refresh() } } }
                    }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 4
                        Repeater {
                            model: ["ALL","RX","TX","Command","Status","Outputs","Lab"]
                            Key { required property string modelData; label: modelData; active: eng.filter===modelData; onClicked: eng.filter=modelData }
                        }
                        Item { Layout.fillWidth: true }
                        Label { text: eng.frozen ? "FROZEN" : "LIVE"; color: eng.frozen ? eng.amber : eng.green }
                    }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 7
                        Label { text: "TIME (s)"; Layout.preferredWidth: 68 }
                        Label { text: "DIR"; Layout.preferredWidth: 30 }
                        Label { text: "ID"; Layout.preferredWidth: 54 }
                        Label { text: "TYPE"; Layout.preferredWidth: 65 }
                        Label { text: "8 DATA BYTES"; Layout.fillWidth: true }
                        Label { text: "CTR"; Layout.preferredWidth: 32 }
                        Label { text: "CHECK"; Layout.preferredWidth: 62 }
                    }
                    ListView {
                        id: traceList
                        Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                        model: eng.filtered
                        boundsBehavior: Flickable.StopAtBounds
                        delegate: Rectangle {
                            required property var modelData
                            required property int index
                            width: traceList.width; height: 22
                            color: eng.selected && eng.selected.seq===modelData.seq ? "#284352" : index%2 ? "#1B2934" : "transparent"
                            RowLayout {
                                anchors.fill: parent; spacing: 7
                                Value { text: modelData.time.toFixed(3); Layout.preferredWidth: 68; font.pixelSize: 11 }
                                Value { text: modelData.direction; color: modelData.direction==="RX"?eng.cyan:eng.amber; Layout.preferredWidth: 30; font.pixelSize: 11 }
                                Value { text: modelData.id; Layout.preferredWidth: 54; font.pixelSize: 11 }
                                Label { text: modelData.type; Layout.preferredWidth: 65 }
                                Value { text: modelData.bytes; Layout.fillWidth: true; font.pixelSize: 11; elide: Text.ElideRight }
                                Value { text: modelData.counter; Layout.preferredWidth: 32; font.pixelSize: 11 }
                                Label { text: modelData.direction==="TX"?"SENT*":modelData.valid?"PASS":"IGNORED"; color: modelData.valid?eng.green:eng.amber; Layout.preferredWidth: 62 }
                            }
                            MouseArea { anchors.fill: parent; onClicked: { eng.selected=modelData; eng.frozen=true } }
                        }
                    }
                    Label {
                        Layout.fillWidth: true; elide: Text.ElideRight
                        text: eng.selected ? eng.selected.id+" • "+eng.selected.type+" • "+eng.selected.bytes+"  |  B6 counter: "+eng.selected.counter+"  B7 checksum: "+eng.selected.bytes.slice(-2) : "*TX send attempt, not delivery. Select a frame to freeze and inspect. Latest 256 frames."
                    }
                }
            }
        }

        ColumnLayout {
            Layout.preferredWidth: 330; Layout.fillHeight: true; spacing: 10
            Panel {
                Layout.fillWidth: true; Layout.preferredHeight: 225
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 10; spacing: 3
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "CABIN / SENSOR VIEW" }
                        Item { Layout.fillWidth: true }
                        Label { text: eng.live?"LIVE":"STALE"; color: eng.live?eng.green:eng.red }
                    }
                    CarView {
                        Layout.fillWidth: true; Layout.fillHeight: true
                        cabin: eng.cabin; known: eng.known
                        heater: eng.client.outputsLive?eng.client.heater:0
                        cooler: eng.client.outputsLive?eng.client.cooler:0
                        fan: eng.client.outputsLive?eng.client.fan:0
                        frontOk: eng.frontValid; rearOk: eng.rearValid
                        frontText: eng.temp(eng.client.front,eng.frontValid)
                        rearText: eng.temp(eng.client.rear,eng.rearValid)
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout { Label { text: "CABIN EST." }; Value { text: eng.temp(eng.cabin,eng.known); font.pixelSize: 22 } }
                        Item { Layout.fillWidth: true }
                        ColumnLayout { Label { text: "OUTSIDE SET" } Value { text: eng.client.outside.toFixed(0)+"°"; font.pixelSize: 22 } }
                        Item { Layout.fillWidth: true }
                        ColumnLayout { Label { text: "TARGET" } Value { text: eng.client.setpoint.toFixed(1)+"°"; font.pixelSize: 22 } }
                    }
                }
            }
            Panel {
                Layout.fillWidth: true; Layout.preferredHeight: 222
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 10; spacing: 5
                    Label { text: "COMMANDS / FAULT INJECTION" }
                    RowLayout {
                        Layout.fillWidth: true
                        Key { Layout.fillWidth: true; label: "Power"; active: eng.client.power; onClicked: eng.client.power=!eng.client.power }
                        Key { Layout.fillWidth: true; label: "Precondition"; active: eng.client.precondition; onClicked: eng.client.precondition=!eng.client.precondition }
                        Key { label: "−"; onClicked: eng.client.setpoint-=0.5 }
                        Key { label: "+"; onClicked: eng.client.setpoint+=0.5 }
                    }
                    RowLayout {
                        Label { text: "FAN SET" }
                        Repeater { model: 5; Key { required property int index; Layout.fillWidth: true; Layout.preferredWidth: 32; implicitWidth: 32; label: String(index+1); active: eng.client.fanLevel===index+1; onClicked: eng.client.fanLevel=index+1 } }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Key { Layout.fillWidth: true; label: "Front sensor"; active: eng.client.frontUnplugged; onClicked: { eng.client.frontUnplugged=!eng.client.frontUnplugged; eng.event("Front sensor "+(eng.client.frontUnplugged?"unplug requested":"restore requested"),eng.client.frontUnplugged) } }
                        Key { Layout.fillWidth: true; label: "Rear sensor"; active: eng.client.rearUnplugged; onClicked: { eng.client.rearUnplugged=!eng.client.rearUnplugged; eng.event("Rear sensor "+(eng.client.rearUnplugged?"unplug requested":"restore requested"),eng.client.rearUnplugged) } }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Key { Layout.fillWidth: true; label: "Rear drift"; active: eng.client.rearDrifting; onClicked: { eng.client.rearDrifting=!eng.client.rearDrifting; eng.event("Rear drift "+(eng.client.rearDrifting?"requested":"restore requested"),eng.client.rearDrifting) } }
                        Key { Layout.fillWidth: true; label: "Bus cut"; active: eng.client.busCut; onClicked: { eng.client.busCut=!eng.client.busCut; eng.event("Bus "+(eng.client.busCut?"cut requested":"restore requested"),eng.client.busCut) } }
                        Key { label: "Clear"; onClicked: { eng.client.clearFault(); eng.event("Fault clear requested",false) } }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "WEATHER" }
                        Repeater { model: [-15,5,38]; Key { required property int modelData; Layout.fillWidth: true; label: modelData+"°"; active: eng.client.outside===modelData; onClicked: eng.client.outside=modelData } }
                    }
                }
            }
            Panel {
                Layout.fillWidth: true; Layout.fillHeight: true
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 10; spacing: 4
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "EVENT LOG / OBSERVED STATES" }
                        Item { Layout.fillWidth: true }
                        Label { text: "t+"+eng.client.elapsedSeconds.toFixed(1)+" s" }
                    }
                    ListView {
                        id: eventList
                        Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                        model: eng.events
                        delegate: RowLayout {
                            required property var modelData
                            width: eventList.width; height: 20; spacing: 6
                            Value { text: modelData.time.toFixed(1); color: eng.dim; Layout.preferredWidth: 45; font.pixelSize: 11 }
                            Label { text: modelData.message; color: modelData.severe?eng.red:eng.ink; Layout.fillWidth: true; elide: Text.ElideRight }
                        }
                    }
                    Label { Layout.fillWidth: true; text: "State sampled every 250 ms • trace freeze does not pause car"; wrapMode: Text.WordWrap }
                }
            }
        }
    }
}
