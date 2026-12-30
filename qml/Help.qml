import QtQuick
import "keys.js" as K

Rectangle {
    id: root
    signal closed()
    color: Qt.rgba(theme.background.r, theme.background.g, theme.background.b, 0.8)
    onVisibleChanged: scroll.contentY = 0
    Keys.onPressed: event => {
        const d = K.direction(event), most = scroll.contentHeight - scroll.height
        if (most > 0 && (d === "down" || d === "up")) scroll.contentY = Math.max(0, Math.min(most, scroll.contentY + (d === "down" ? 60 : -60)))
        else root.closed()
        event.accepted = true
    }
    MouseArea { anchors.fill: parent; onClicked: root.closed() }
    readonly property var groups: [
        ["Everywhere", [["h j k l", "Move (or arrows)"], ["Enter", "Open or play"], ["Esc", "Back"], ["/", "Search"],
                        ["0", "Home"], ["1 to 9", "Library"], ["w", "Watchlist"], ["Ctrl R", "Reload"], ["P", "Switch profile"],
                        [",", "Settings"],
                        ["Ctrl Q", "Quit"]]],
        ["Library", [["s", "Sort"], ["f", "Filter"], ["u", "Unwatched only"]]],
        ["Title page", [["r", "Play from the start"], ["m", "Mark watched or unwatched"],
                        ["M", "Mark the season"], ["a", "Add to watchlist"],
                        ["f", "Favorite"], ["v", "Choose a version"]]],
        ["Player", [["Space", "Pause"], ["h l", "Back or ahead 10 seconds"], ["H L", "Back or ahead 1 minute"],
                    ["j k", "Volume"], ["m", "Mute"], ["s", "Subtitles"], ["a", "Audio"], ["v", "Quality"],
                    ["i", "Skip intro or credits"], ["n", "Next episode"],
                    ["[ ]", "Slower or faster"], ["=", "Normal speed"], ["z Z", "Subtitles earlier or later"],
                    ["x X", "Sound earlier or later"], ["f", "Full screen"], ["q", "Stop"]]]]
    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - 32, flow.implicitWidth + 64)
        height: Math.min(parent.height - 32, flow.implicitHeight + 56)
        color: theme.background
        border { width: 2; color: theme.accent }
        radius: theme.radius
        Flickable {
            id: scroll
            anchors { fill: parent; margins: 2 }
            contentHeight: flow.implicitHeight + 52
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            Grid {
                id: flow
                x: 30; y: 26
                columns: root.width > 1080 ? 3 : 1
                columnSpacing: 44; rowSpacing: 20
                Repeater {
                    // The two short lists share a column.
                    model: [[0], [1, 2], [3]]
                    Column {
                        id: stack
                        required property var modelData
                        spacing: 20
                        Repeater {
                            model: stack.modelData.map(i => root.groups[i])
                            Column {
                                required property var modelData
                                spacing: root.width > 1080 ? 7 : 2
                                Label { text: modelData[0]; bottomPadding: 5 }
                                Repeater {
                                    model: modelData[1]
                                    Row {
                                        required property var modelData
                                        Label { width: 80; text: modelData[0]; font.pixelSize: 13; color: theme.accent }
                                        Label { text: modelData[1]; font.pixelSize: 13; color: theme.muted }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
