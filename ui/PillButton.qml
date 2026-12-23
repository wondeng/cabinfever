import QtQuick

Rectangle {
    id: b
    property string label
    property bool on: false
    property color onColor: "#E9E4DA"
    property color onText: "#16181A"
    signal tapped()
    implicitWidth: Math.max(56, t.implicitWidth + 40)
    implicitHeight: 52
    radius: 10
    color: on ? onColor : (area.pressed ? "#3A3F43" : "#2A2E31")
    border.width: activeFocus ? 2 : 0
    border.color: "#E9E4DA"
    opacity: enabled ? 1 : 0.4
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: tapped()
    Keys.onSpacePressed: tapped()
    Keys.onReturnPressed: tapped()
    Text {
        id: t
        anchors.centerIn: parent
        text: b.label
        color: b.on ? b.onText : "#E9E4DA"
        font.pixelSize: 17
        font.weight: Font.Medium
    }
    MouseArea { id: area; anchors.fill: parent; onClicked: b.tapped() }
}
