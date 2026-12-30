import QtQuick
import Komegura 1.0
import "keys.js" as K

// Who is signed in, and where.
FocusScope {
    id: root
    readonly property bool settings: true
    property int current: 0
    readonly property var hints: [["j k", "Move"], ["Enter", "Select"], ["Esc", "Back"]]
    readonly property var rows: [
        { name: "Profile", value: api.profileName, action: "Switch profile", key: "P", run: () => window.switchProfile() },
        { name: "User", value: api.username, action: "Switch user", key: "", run: () => window.switchUser() },
        { name: "Server", value: api.server, action: "Change server", key: "", run: () => window.switchServer() },
        { name: "HDR", value: hdr.text, action: hdr.action, key: "", run: () => hdr.next() },
        { name: "", value: "", action: "Sign out", key: "", run: () => api.signOut() }]
    QtObject {
        id: hdr
        readonly property var player: playback.player
        readonly property int mode: player ? player.hdrMode : MpvItem.Automatic
        readonly property string text: !player || !player.hdrAvailable ? "Converted, HDR isn't supported here"
            : ["When the screen is in HDR mode", "Always sent as HDR", "Always converted"][mode]
        readonly property string action: "Change"
        function next() {
            if (player && player.hdrAvailable) player.hdrMode = (mode + 1) % 3
            else window.say("HDR video needs a desktop with colour management, such as Hyprland.")
        }
    }
    function reload() {}
    Keys.onPressed: event => {
        const d = K.direction(event)
        if (d === "down") current = Math.min(rows.length - 1, current + 1)
        else if (d === "up") current = Math.max(0, current - 1)
        else if (d === "ok") rows[current].run()
        else return
        event.accepted = true
    }
    Column {
        x: Math.max(32, (parent.width - width) / 2); y: 32
        width: Math.min(parent.width - 64, 640)
        spacing: 10
        Label { text: "Settings"; font.pixelSize: 26; bottomPadding: 14 }
        Repeater {
            model: root.rows
            Item {
                required property var modelData
                required property int index
                width: parent.width; height: 44
                Label { id: name; anchors.verticalCenter: parent.verticalCenter; width: 90; text: modelData.name; color: theme.muted }
                Label {
                    anchors { left: name.right; right: button.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
                    text: modelData.value
                }
                Action {
                    id: button
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    text: modelData.action; key: modelData.key
                    current: root.current === index
                    onHovered: root.current = index
                    onActivated: { root.current = index; modelData.run() }
                }
            }
        }
        Item {
            width: parent.width; height: 44
            Label { id: mpvName; anchors.verticalCenter: parent.verticalCenter; width: 90; text: "mpv"; color: theme.muted }
            Label {
                readonly property string file: playback.mpvSettings()
                anchors { left: mpvName.right; right: parent.right; verticalCenter: parent.verticalCenter }
                text: file ? "Settings from " + file : "Default settings, no mpv.conf found"
            }
        }
        Label { topPadding: 14; font.pixelSize: 12; color: theme.muted; text: "Komegura " + Qt.application.version }
    }
}
