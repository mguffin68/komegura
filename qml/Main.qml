import QtQuick
import QtQuick.Window
import "keys.js" as K

Window {
    id: window
    width: 1280; height: 800
    minimumWidth: 480; minimumHeight: 360
    visible: true
    color: player.hdr ? "transparent" : theme.background
    title: playback.active && playback.title ? playback.title + " - Komegura" : "Komegura"

    property bool fullscreen: false
    property var libraries: []
    property string tab: "home"
    property string signInMessage
    property bool choosingProfile: false
    property point pointer: Qt.point(-1, -1)
    // Qt also reports movement when something slides under a resting mouse.
    // Only a mouse that really moved may change the selection.
    function pointed(area, mouse) {
        const p = area.mapToItem(null, mouse.x, mouse.y)
        if (Math.abs(p.x - pointer.x) < 1 && Math.abs(p.y - pointer.y) < 1) return false
        pointer = Qt.point(p.x, p.y)
        return true
    }
    property var pages: []            // [{ component, properties, object }]
    readonly property var page: pages.length ? pages[pages.length - 1].object : null
    readonly property bool browsing: api.signedIn && api.profileId !== ""
    onFullscreenChanged: visibility = fullscreen ? Window.FullScreen : Window.Windowed

    Component { id: connectPage; Connect {} }
    Component { id: signInPage; SignIn {} }
    Component { id: profilePage; Profiles {} }
    Component { id: homePage; Home {} }
    Component { id: libraryPage; Library {} }
    Component { id: detailPage; Detail {} }
    Component { id: settingsPage; Settings {} }

    function push(component, properties) {
        if (page) page.visible = false
        const object = component.createObject(stage, properties || {})
        object.anchors.fill = stage
        pages = pages.concat([{ object: object }])
        object.forceActiveFocus()
    }
    function clear() {
        const old = pages
        pages = []
        old.forEach(p => p.object.destroy())
    }
    function back() {
        if (page && page.back && page.back()) return
        if (pages.length < 2) { if (browsing && tab !== "home") go("home"); return }
        const top = page
        pages = pages.slice(0, -1)
        top.destroy()
        page.visible = true
        page.forceActiveFocus()
        page.reload()
    }
    // Shows whatever the current sign-in state calls for.
    function route() {
        clear()
        if (!api.server) push(connectPage)
        else if (!api.signedIn) push(signInPage)
        else if (api.profileId === "") push(profilePage)
        else { choosingProfile = false; signInMessage = ""; loadLibraries(); go("home") }
    }
    function changeServer() { clear(); push(connectPage) }
    function openSettings() { if (!(page && page.settings)) push(settingsPage) }
    function switchProfile() { choosingProfile = true; libraries = []; api.leaveProfile(); route() }
    // These two open on top of the settings, so Esc returns to the running
    // session. It only ends once the new sign-in or server has worked.
    function switchUser() { push(signInPage, { switching: true }) }
    function switchServer() { push(connectPage, { switching: true }) }
    function go(name) {
        clear()
        tab = name
        if (name === "home") push(homePage)
        else if (name === "watchlist") push(libraryPage, { title: "Watchlist", source: "/watchlist" })
        else if (name === "search") push(libraryPage, { searching: true, source: "/catalog?type=video&skip_total=true" })
        else {
            const l = libraries.find(x => x.id === name)
            push(libraryPage, { title: l.name, libraryId: String(l.id), source: "/catalog?skip_total=true&library_id=" + encodeURIComponent(l.id) })
        }
    }
    function loadLibraries() {
        api.get("/user/libraries", (ok, data) => {
            if (ok) libraries = data.items.filter(l => ["movies", "series", "mixed"].includes(l.type))
        })
    }
    function openItem(item) {
        push(detailPage, { contentId: item.type === "season" && item.series_id ? item.series_id : item.content_id, season: item.season_number || 0 })
    }
    function say(message) { toast.text = message; toastTimer.restart() }
    property var onPick: null
    function pick(title, rows, chosen, done) { onPick = done; picker.open(title, rows, chosen) }
    function focusPage() { if (playback.active) player.forceActiveFocus(); else if (page) page.forceActiveFocus() }

    Component.onCompleted: route()
    Connections {
        target: api
        function onSignedOut(reason) { window.signInMessage = reason; window.libraries = []; window.route() }
        function onSignOutUnconfirmed() { window.say("Signed out here, but the server couldn't be told yet. Komegura keeps trying while it is open.") }
        function onSessionChanged() {
            // The server asked for the profile's PIN again.
            if (api.signedIn && api.profileId === "" && window.libraries.length && !window.choosingProfile && !(window.page && window.page.switching)) { window.libraries = []; Qt.callLater(window.route) }
        }
    }
    Connections {
        target: playback
        function onEnded() {
            window.fullscreen = false
            if (playback.notice) window.say(playback.notice)
            if (window.page) { window.page.forceActiveFocus(); window.page.reload() }
        }
    }

    Item {
        id: root
        anchors.fill: parent
        focus: true
        Keys.onPressed: event => {
            const c = event.text
            if (event.key === Qt.Key_Q && event.modifiers & Qt.ControlModifier) Qt.quit()
            else if (playback.active) return
            else if (event.key === Qt.Key_R && event.modifiers & Qt.ControlModifier) { if (page) page.reload() }
            else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Backspace) back()
            else if (!K.plain(event)) return
            else if (c === "?") { help.visible = true; help.forceActiveFocus() }
            else if (event.key === Qt.Key_F11) window.fullscreen = !window.fullscreen
            else if (!browsing) return
            else if (c === "/") go("search")
            else if (c === "0") go("home")
            else if (c === "w") go("watchlist")
            else if (c === "P") switchProfile()
            else if (c === ",") openSettings()
            else if (c >= "1" && c <= "9" && libraries[Number(c) - 1]) go(libraries[Number(c) - 1].id)
            else return
            event.accepted = true
        }

        Rectangle {
            id: top
            opacity: player.hdr ? 0 : 1
            visible: window.browsing
            width: parent.width; height: visible ? 44 : 0
            color: theme.background
            z: 1
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: theme.line }
            ListView {
                anchors { left: parent.left; leftMargin: 32; right: who.left; rightMargin: 20; top: parent.top; bottom: parent.bottom }
                orientation: ListView.Horizontal
                clip: true
                spacing: 26
                boundsBehavior: Flickable.StopAtBounds
                model: [{ id: "home", name: "Home", key: "0" }].concat(window.libraries.map((l, i) => ({ id: l.id, name: l.name, key: i < 9 ? String(i + 1) : "" })))
                    .concat([{ id: "watchlist", name: "Watchlist", key: "w" }, { id: "search", name: "Search", key: "/" }])
                delegate: Row {
                    required property var modelData
                    height: 43
                    spacing: 7
                    Label { anchors.verticalCenter: parent.verticalCenter; text: modelData.key; font.pixelSize: 12; color: theme.muted }
                    Label { anchors.verticalCenter: parent.verticalCenter; text: modelData.name; color: window.tab === modelData.id ? theme.accent : theme.foreground
                        MouseArea { anchors { fill: parent; margins: -10 } cursorShape: Qt.PointingHandCursor; onClicked: window.go(modelData.id) } }
                }
            }
            Label { id: who; anchors { right: parent.right; rightMargin: 32; verticalCenter: parent.verticalCenter }
                text: api.profileName || "Settings"
                color: whoArea.containsMouse || window.page && window.page.settings ? theme.accent : theme.muted
                Accessible.role: Accessible.Button
                Accessible.name: "Settings"
                Accessible.onPressAction: window.openSettings()
                MouseArea { id: whoArea; anchors { fill: parent; margins: -10 } hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: window.openSettings() }
            }
        }
        Item {
            id: stage
            opacity: player.hdr ? 0 : 1
            anchors { left: parent.left; right: parent.right; top: top.bottom; bottom: bottom.top }
            clip: true
        }
        Rectangle {
            id: bottom
            opacity: player.hdr ? 0 : 1
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 32
            color: theme.background
            clip: true
            Rectangle { width: parent.width; height: 1; color: theme.line }
            Hints { x: 32; anchors.verticalCenter: parent.verticalCenter; keys: window.page && window.page.hints || [] }
        }
        Player { id: player; anchors.fill: parent; visible: playback.active || hdrInPlace; z: 2 }
        PickList { id: picker; anchors.fill: parent; z: 3; onPicked: v => { if (window.onPick) window.onPick(v) } onClosed: window.focusPage() }
        Help { id: help; anchors.fill: parent; visible: false; z: 3; onClosed: { visible = false; window.focusPage() } }
        Rectangle {
            visible: toastTimer.running
            z: 4
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 52 }
            width: Math.min(parent.width - 48, toast.implicitWidth + 32); height: toast.implicitHeight + 20
            color: theme.background
            radius: theme.radius
            border { width: 1; color: theme.accent }
            Label { id: toast; anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 24) }
            Timer { id: toastTimer; interval: 5000 }
        }
    }
}
