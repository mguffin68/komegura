import QtQuick

// The pages at the top, the person and the settings at the bottom.
Rectangle {
    id: root
    property bool narrow: false
    readonly property bool inSettings: window.pages.some(p => !!p.object.settings)
    readonly property real side: narrow ? 6 : 12
    implicitWidth: narrow ? 56 : 208
    color: theme.background
    Rectangle { anchors { right: parent.right; top: parent.top; bottom: parent.bottom } width: 1; color: theme.line }
    Item {
        id: header
        width: parent.width; height: 62
        Mark { id: mark; x: root.narrow ? (parent.width - width) / 2 : 24; anchors.verticalCenter: parent.verticalCenter }
        Label {
            visible: !root.narrow
            anchors { left: mark.right; leftMargin: 10; right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
            text: "Komegura"
            font.pixelSize: 17
        }
    }
    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; margins: root.side; top: header.bottom; bottom: footer.top; bottomMargin: 10 }
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: [{ id: "home", name: "Home", key: "0" }].concat(window.libraries.map((l, i) => ({ id: l.id, name: l.name, key: i < 9 ? String(i + 1) : "" })))
            .concat([{ id: "watchlist", name: "Watchlist", key: "w" }, { id: "search", name: "Search", key: "/" }])
        // With many libraries or a short window the list scrolls to the open page.
        currentIndex: model.findIndex(m => String(m.id) === window.tab)
        highlightMoveDuration: 140
        delegate: SidebarItem {
            required property var modelData
            narrow: root.narrow
            text: modelData.name; key: modelData.key
            current: window.tab === String(modelData.id) && !root.inSettings
            onActivated: window.go(modelData.id)
        }
    }
    Column {
        id: footer
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: root.side }
        Rectangle { width: parent.width; height: 1; color: theme.line }
        Item { width: 1; height: 8 }
        SidebarItem { narrow: root.narrow; text: api.profileName || "Profile"; key: "P"; Accessible.name: "Switch profile, " + text; onActivated: window.switchProfile() }
        SidebarItem { narrow: root.narrow; text: "Settings"; key: ","; current: root.inSettings; onActivated: window.openSettings() }
        Label {
            x: root.narrow ? (parent.width - width) / 2 : 12
            topPadding: 8
            text: Qt.application.version
            font.pixelSize: root.narrow ? 11 : 12
            color: theme.muted
        }
    }
}
