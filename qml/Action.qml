import QtQuick

// A button that reads as a line of text until it is the current one.
Rectangle {
    id: root
    property string text
    property string key
    property bool current: false
    property bool enabled_: true
    signal activated()
    signal hovered()
    implicitWidth: row.implicitWidth + 24
    implicitHeight: 34
    radius: theme.radius
    color: current ? theme.accent : mouse.containsMouse ? theme.surface : "transparent"
    border.width: 1
    border.color: current ? theme.accent : theme.line
    opacity: enabled_ ? 1 : 0.5
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.onPressAction: root.activated()
    Row {
        id: row
        anchors.centerIn: parent
        spacing: 10
        Label { text: root.text; color: root.current ? theme.onAccent : theme.foreground }
        Label { visible: root.key !== ""; text: root.key; color: root.current ? theme.onAccent : theme.muted }
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        onPositionChanged: event => { if (window.pointed(mouse, event)) root.hovered() }
        onClicked: if (root.enabled_) root.activated()
    }
}
