import QtQuick

// One line of the sidebar. In a narrow window only its key is shown.
Rectangle {
    id: root
    property string text
    property string key
    property bool current: false
    property bool narrow: false
    signal activated()
    width: parent ? parent.width : 0
    height: 38
    color: current || mouse.containsMouse ? theme.surface : "transparent"
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.onPressAction: root.activated()
    Rectangle { visible: root.current; width: 2; height: parent.height; color: theme.accent }
    Label {
        visible: !root.narrow
        anchors { left: parent.left; leftMargin: 12; right: shortcut.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
        text: root.text
        color: root.current ? theme.accent : theme.foreground
    }
    Label {
        id: shortcut
        anchors.verticalCenter: parent.verticalCenter
        x: root.narrow ? (parent.width - width) / 2 : parent.width - width - 12
        // Libraries after the ninth have no key.
        text: root.key || (root.narrow ? root.text.charAt(0) : "")
        font.pixelSize: root.narrow ? 14 : 12
        color: root.narrow && root.current ? theme.accent : theme.muted
    }
    MouseArea { id: mouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.activated() }
}
