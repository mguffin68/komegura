import QtQuick
import "keys.js" as K

// A small menu over the page. Set rows to [{ text, detail, value }].
FocusScope {
    id: root
    property string title
    property var rows: []
    property var chosen
    property bool shown: false
    signal picked(var value)
    signal closed()
    visible: shown
    function open(title_, rows_, chosen_) {
        title = title_; rows = rows_; chosen = chosen_
        list.currentIndex = Math.max(0, rows_.findIndex(r => r.value === chosen_))
        shown = true
        forceActiveFocus()
    }
    function close() { shown = false; closed() }
    Keys.onPressed: event => {
        const d = K.direction(event)
        if (d === "down") list.incrementCurrentIndex()
        else if (d === "up") list.decrementCurrentIndex()
        else if (d === "ok" || d === "right") choose(list.currentIndex)
        else close()
        event.accepted = true
    }
    function choose(i) {
        const row = rows[i]
        close()
        if (row) picked(row.value)
    }
    MouseArea { anchors.fill: parent; onClicked: root.close() }
    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 480)
        height: Math.min(parent.height - 48, 58 + list.contentHeight)
        color: theme.background
        border { width: 2; color: theme.accent }
        radius: theme.radius
        MouseArea { anchors.fill: parent }
        Label { x: 18; y: 15; text: root.title; color: theme.muted }
        ListView {
            id: list
            anchors { fill: parent; topMargin: 46; margins: 8 }
            clip: true
            model: root.rows
            boundsBehavior: Flickable.StopAtBounds
            highlightMoveDuration: 0
            delegate: Rectangle {
                required property var modelData
                required property int index
                width: ListView.view.width; height: 34
                radius: theme.radius
                color: ListView.isCurrentItem ? theme.accent : "transparent"
                readonly property bool here: ListView.isCurrentItem
                readonly property color ink: here ? theme.onAccent : theme.foreground
                Label { x: 10; anchors.verticalCenter: parent.verticalCenter; text: modelData.value === root.chosen ? "•" : ""; color: ink }
                Label {
                    id: main
                    x: 28; anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, parent.width - 40)
                    text: modelData.text; color: ink
                }
                Label {
                    anchors { left: main.right; leftMargin: 12; right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                    text: modelData.detail || ""
                    horizontalAlignment: Text.AlignRight
                    font.pixelSize: 12
                    color: here ? theme.onAccent : theme.muted
                }
                MouseArea {
                    id: area
                    anchors.fill: parent; hoverEnabled: true
                    onPositionChanged: mouse => { if (window.pointed(area, mouse)) list.currentIndex = index }
                    onClicked: root.choose(index)
                }
            }
        }
    }
}
