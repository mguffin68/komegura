import QtQuick

FocusScope {
    id: root
    property bool switching: false // opened from the settings, still signed in
    property bool busy: false
    property string error
    readonly property var hints: [["Enter", "Connect"]].concat(switching ? [["Esc", "Back"]] : [])
    function reload() {}
    function go() {
        if (busy || field.text.trim() === "") return
        busy = true; error = ""
        api.connectTo(field.text, (ok, data, message) => {
            busy = false
            if (ok) { window.libraries = []; window.route() }
            else error = message
        })
    }
    Column {
        anchors.centerIn: parent
        width: Math.min(parent.width - 64, 440)
        spacing: 14
        Label { text: root.switching ? "Change server" : "Komegura"; font.pixelSize: 26 }
        Label { width: parent.width; wrapMode: Text.Wrap; color: theme.muted; text: root.switching ? "Enter the address of another Silo server. You will be signed out of this one." : "Enter the address of your Silo server." }
        Field {
            id: field
            width: parent.width
            focus: true
            input.focus: true
            text: root.switching ? "" : api.server
            placeholder: "silo.example.com"
            onAccepted: root.go()
        }
        Action { text: root.busy ? "Connecting…" : "Connect"; current: true; enabled_: !root.busy; onActivated: root.go() }
        Label { width: parent.width; visible: text !== ""; wrapMode: Text.Wrap; color: theme.red; text: root.error }
    }
}
