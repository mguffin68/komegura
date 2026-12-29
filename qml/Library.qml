import QtQuick
import "keys.js" as K

// A grid of titles: one library, the watchlist, or search results.
FocusScope {
    id: root
    property string title
    property string source           // API path without paging
    property bool searching: false
    property bool sortable: false
    property var items: []
    property string cursor
    property int total: -1
    property bool loading: false
    property string error
    property int generation: 0
    readonly property var sorts: [["title", "Title"], ["-added_at", "Recently added"], ["-release_date", "Newest"], ["-rating", "Highest rated"]]
    property int sort: 0
    readonly property var hints: (searching && field.input.activeFocus ? [["Enter", "To results"]] : [["h j k l", "Move"], ["Enter", "Open"]])
        .concat(sortable ? [["s", "Sort: " + sorts[sort][1]]] : []).concat([["Esc", "Back"]])
    Component.onCompleted: { if (searching) field.input.forceActiveFocus(); else { grid.forceActiveFocus(); Qt.callLater(reload) } }
    function reload() { fetch(true) }
    function fetch(fresh) {
        if (!fresh && (loading || cursor === "")) return
        if (searching && field.text.trim() === "") { ++generation; items = []; cursor = ""; error = ""; loading = false; return }
        const g = fresh ? ++generation : generation
        loading = true; error = ""
        let path = source + (source.includes("?") ? "&" : "?") + "limit=" + (fresh && items.length > 60 && !searching ? Math.min(200, items.length) : 60)
            + "&poster_width=" + Math.ceil(Math.max(120, grid.posterWidth) * Screen.devicePixelRatio)
        if (searching) path += "&q=" + encodeURIComponent(field.text.trim())
        if (sortable) path += "&sort=" + sorts[sort][0]
        if (!fresh) path += "&cursor=" + encodeURIComponent(cursor)
        api.get(path, (ok, data, message) => {
            if (g !== generation) return
            loading = false
            if (!ok) { error = message; return }
            const at = fresh && searching ? 0 : Math.max(0, grid.currentIndex), y = grid.contentY
            items = fresh ? data.items : items.concat(data.items)
            cursor = data.page && data.page.has_more ? data.page.next_cursor || "" : ""
            grid.currentIndex = Math.min(at, items.length - 1)
            if (!(fresh && searching)) grid.contentY = y
        })
    }
    Timer { id: typing; interval: 250; onTriggered: root.fetch(true) }
    Column {
        id: header
        x: 32; y: 20
        width: parent.width - 64
        Label { visible: !root.searching; text: root.title; font.pixelSize: 22 }
        Field {
            id: field
            visible: root.searching
            width: Math.min(parent.width, 560)
            placeholder: "Search films and series"
            input.onTextEdited: typing.restart()
            onAccepted: if (root.items.length) grid.forceActiveFocus()
            Keys.onDownPressed: if (root.items.length) grid.forceActiveFocus()
        }
    }
    GridView {
        id: grid
        readonly property int columns: Math.max(2, Math.floor((width - 40) / 200))
        readonly property real posterWidth: Math.floor((width - 40) / columns) - 20
        anchors { fill: parent; topMargin: header.height + 36; leftMargin: 32; rightMargin: 8 }
        cellWidth: Math.floor((width - 40) / columns)
        cellHeight: Math.round(posterWidth * 1.5) + 66
        topMargin: 6
        clip: true
        model: root.items
        boundsBehavior: Flickable.StopAtBounds
        highlightMoveDuration: 140
        cacheBuffer: 800
        onContentYChanged: if (contentHeight - contentY < height * 2.5) root.fetch(false)
        onCurrentIndexChanged: if (currentIndex > count - columns * 3) root.fetch(false)
        Keys.onPressed: event => {
            const d = K.direction(event)
            highlightFollowsCurrentItem = true
            if (d === "left") moveCurrentIndexLeft()
            else if (d === "right") moveCurrentIndexRight()
            else if (d === "down") moveCurrentIndexDown()
            else if (d === "up") {
                if (root.searching && currentIndex < columns) field.input.forceActiveFocus()
                else moveCurrentIndexUp()
            }
            else if (event.key === Qt.Key_PageDown) for (let i = 0; i < 3; ++i) moveCurrentIndexDown()
            else if (event.key === Qt.Key_PageUp) for (let i = 0; i < 3; ++i) moveCurrentIndexUp()
            else if (event.text === "g") currentIndex = 0
            else if (event.text === "G") currentIndex = count - 1
            else if (event.text === "s" && root.sortable) { root.sort = (root.sort + 1) % root.sorts.length; root.items = []; root.reload() }
            else if (d === "ok" && root.items[currentIndex]) window.openItem(root.items[currentIndex])
            else return
            event.accepted = true
        }
        delegate: Item {
            required property var modelData
            required property int index
            width: grid.cellWidth; height: grid.cellHeight
            Card {
                x: 5
                item: modelData
                pictureWidth: grid.posterWidth
                current: grid.activeFocus && grid.currentIndex === index
                onHovered: if (!root.searching || grid.activeFocus) { grid.highlightFollowsCurrentItem = false; grid.currentIndex = index }
                onActivated: { grid.currentIndex = index; window.openItem(modelData) }
            }
        }
    }
    Label {
        anchors.centerIn: parent
        width: parent.width - 64
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        visible: root.items.length === 0 && (!root.searching || field.text.trim() !== "")
        color: root.error ? theme.red : theme.muted
        text: root.error || (root.loading ? "Loading…" : root.searching ? "No matches." : "Nothing here yet.")
    }
}
