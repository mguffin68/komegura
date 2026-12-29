import QtQuick

FocusScope {
    id: root
    property bool switching: false // opened from the settings, still signed in
    property var code: null
    property bool busy: false
    property string error: window.signInMessage
    readonly property var hints: code ? [["Enter", "Open in browser"], ["Esc", "Use a password"]]
                                      : [["Enter", "Sign in"], ["Tab", "Next field"], ["Esc", switching ? "Back" : "Change server"]]
    function reload() {}
    function back() {
        if (code) { api.cancelDeviceLogin(); code = null; name.input.forceActiveFocus() }
        else if (switching) return false
        else window.changeServer()
        return true
    }
    function enter() { window.libraries = []; window.route() }
    function signIn() {
        if (busy || name.text === "") return
        busy = true; error = ""
        api.login(name.text, password.text, (ok, data, message) => {
            busy = false
            password.text = ""
            if (ok) root.enter()
            else { error = message; password.input.forceActiveFocus() }
        })
    }
    function useBrowser() {
        if (busy) return
        busy = true; error = ""
        api.startDeviceLogin((ok, data, message) => {
            busy = false
            if (!ok) { error = message; return }
            code = data
            waiting.forceActiveFocus()
        })
    }
    function openPage() {
        const url = code.verification_uri_complete
        if (/^https?:\/\//.test(url)) Qt.openUrlExternally(url)
    }
    Connections {
        target: api
        function onDeviceLoginFinished(ok, message) {
            root.code = null
            if (ok) root.enter()
            else { root.error = message; name.input.forceActiveFocus() }
        }
    }
    Component.onDestruction: api.cancelDeviceLogin()

    Column {
        visible: !root.code
        anchors.centerIn: parent
        width: Math.min(parent.width - 64, 440)
        spacing: 14
        Label { text: root.switching ? "Switch user" : "Sign in"; font.pixelSize: 26 }
        Label { width: parent.width; color: theme.muted; wrapMode: Text.Wrap
            text: api.server + (root.switching ? "\n" + api.username + " stays signed in until this works." : "") }
        Label { width: parent.width; visible: api.exposed; color: theme.yellow; wrapMode: Text.Wrap
            text: "This connection isn't encrypted. Others on the way to the server can read your password." }
        Field { id: name; width: parent.width; focus: true; input.focus: true; placeholder: "Username"
            onAccepted: password.input.forceActiveFocus(); KeyNavigation.tab: password.input; input.KeyNavigation.tab: password.input }
        Field { id: password; width: parent.width; secret: true; placeholder: "Password"
            onAccepted: root.signIn(); input.KeyNavigation.tab: browser; input.KeyNavigation.backtab: name.input }
        Row {
            spacing: 12
            Action { text: root.busy ? "Signing in…" : "Sign in"; current: !browser.activeFocus; enabled_: !root.busy; onActivated: root.signIn() }
            Action { id: browser; text: "Use my browser instead"; current: activeFocus; enabled_: !root.busy; onActivated: root.useBrowser()
                Keys.onReturnPressed: root.useBrowser(); KeyNavigation.tab: name.input }
        }
        Label { width: parent.width; visible: text !== ""; wrapMode: Text.Wrap; color: theme.red; text: root.error }
    }

    Column {
        id: waiting
        visible: !!root.code
        anchors.centerIn: parent
        width: Math.min(parent.width - 64, 520)
        spacing: 14
        Keys.onReturnPressed: root.openPage()
        Label { text: "Approve this sign-in"; font.pixelSize: 26 }
        Label { width: parent.width; wrapMode: Text.Wrap; color: theme.muted
            text: root.code ? "Open " + root.code.verification_uri + " on any device where you're signed in to Silo, and enter this code:" : "" }
        Label { text: root.code ? root.code.user_code : ""; font.pixelSize: 40; font.letterSpacing: 4; color: theme.accent }
        Row {
            spacing: 12
            Action { text: "Open in browser"; current: true; onActivated: root.openPage() }
            Action { text: "Use a password"; onActivated: root.back() }
        }
        Label { text: "Waiting for approval…"; color: theme.muted }
    }
}
