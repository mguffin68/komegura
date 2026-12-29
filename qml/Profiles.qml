import QtQuick
import "keys.js" as K

FocusScope {
    id: root
    property var profiles: []
    property var asking: null
    property string error
    property bool loading: true
    readonly property var hints: asking ? [["Enter", "Unlock"], ["Esc", "Back"]] : [["h l", "Move"], ["Enter", "Choose"], ["o", "Sign out"]]
    Component.onCompleted: reload()
    function reload() {
        loading = true; error = ""
        api.get("/profiles", (ok, data, message) => {
            loading = false
            if (!ok) { error = message; return }
            profiles = data.items
            if (profiles.length === 1 && !profiles[0].has_pin && !window.choosingProfile) choose(profiles[0])
        })
    }
    function choose(p) {
        if (p.has_pin) { asking = p; pin.text = ""; pin.input.forceActiveFocus(); return }
        api.selectProfile(p.id, p.name, "")
        window.route()
    }
    function unlock() {
        const p = asking
        api.send("POST", "/profiles/" + encodeURIComponent(p.id) + "/verify-pin", { pin: pin.text }, (ok, data, message) => {
            pin.text = ""
            if (ok && data.valid) { api.selectProfile(p.id, p.name, data.profile_token || ""); window.route() }
            else error = ok ? "That PIN isn't right." : message
        })
    }
    function back() {
        if (asking) { asking = null; error = ""; row.forceActiveFocus(); return true }
        return false
    }
    Column {
        anchors.centerIn: parent
        spacing: 28
        Label { anchors.horizontalCenter: parent.horizontalCenter; font.pixelSize: 26
            text: root.asking ? "PIN for " + root.asking.name : root.loading ? "Loading…" : "Who's watching?" }
        ListView {
            id: row
            visible: !root.asking
            focus: true
            width: Math.min(root.width - 48, contentWidth); height: 150
            orientation: ListView.Horizontal
            spacing: 20
            model: root.profiles
            Keys.onPressed: event => {
                const d = K.direction(event)
                if (d === "left") decrementCurrentIndex()
                else if (d === "right") incrementCurrentIndex()
                else if (d === "ok" && currentIndex >= 0) root.choose(root.profiles[currentIndex])
                else if (event.key === Qt.Key_O && K.plain(event)) api.signOut()
                else return
                event.accepted = true
            }
            delegate: Rectangle {
                required property var modelData
                required property int index
                width: 130; height: 150
                radius: theme.radius
                color: theme.surface
                border { width: 2; color: ListView.isCurrentItem ? theme.accent : "transparent" }
                Label { anchors { centerIn: parent; verticalCenterOffset: -14 } text: modelData.name.charAt(0).toUpperCase(); font.pixelSize: 44; color: theme.accent }
                Label { anchors { bottom: parent.bottom; bottomMargin: 12; left: parent.left; right: parent.right; margins: 8 }
                    horizontalAlignment: Text.AlignHCenter; text: modelData.name + (modelData.has_pin ? " (PIN)" : "") }
                MouseArea { anchors.fill: parent; hoverEnabled: true; onPositionChanged: row.currentIndex = index; onClicked: root.choose(modelData) }
            }
        }
        Field { id: pin; visible: !!root.asking; width: 260; secret: true; placeholder: "PIN"
            anchors.horizontalCenter: parent.horizontalCenter; onAccepted: root.unlock() }
        Label { anchors.horizontalCenter: parent.horizontalCenter; visible: text !== ""; color: theme.red; text: root.error }
    }
}
