import QtQuick

FocusScope {
    id: root
    property bool busy: false
    property string error
    readonly property var hints: [["Enter", "Connect"]]
    function reload() {}
    function go() {
        if (busy || field.text.trim() === "") return
        busy = true; error = ""
        api.connectTo(field.text, (ok, data, message) => {
            busy = false
            if (ok) window.route()
            else error = message
        })
    }
    Column {
        anchors.centerIn: parent
        width: Math.min(parent.width - 64, 440)
        spacing: 14
        Label { text: "Komegura"; font.pixelSize: 26 }
        Label { width: parent.width; wrapMode: Text.Wrap; color: theme.muted; text: "Enter the address of your Silo server." }
        Field {
            id: field
            width: parent.width
            focus: true
            input.focus: true
            text: api.server
            placeholder: "silo.example.com"
            onAccepted: root.go()
        }
        Action { text: root.busy ? "Connecting…" : "Connect"; current: true; enabled_: !root.busy; onActivated: root.go() }
        Label { width: parent.width; visible: text !== ""; wrapMode: Text.Wrap; color: theme.red; text: root.error }
    }
}
