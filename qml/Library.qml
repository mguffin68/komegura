import QtQuick
import "keys.js" as K

// A grid of titles: one library, the watchlist, or search results.
FocusScope {
    id: root
    property string title
    property string source           // API path without paging
    property bool searching: false
    property string libraryId        // set for a library, which can be sorted and filtered
    readonly property bool sortable: libraryId !== ""
    property var items: []
    property string cursor
    property int total: -1
    property bool loading: false
    property string error
    property int generation: 0
    readonly property var sorts: [["title", "Title"], ["-added_at", "Recently added"], ["-release_date", "Newest"], ["-rating", "Highest rated"]]
    property int sort: 0
    property string genre
    property var years: null         // [from, to]
    property bool unwatched: false
    readonly property var filters: [genre, years ? span(years) : "", unwatched ? "Unwatched" : ""].filter(x => x)
    function span(y) { return y[0] === y[1] ? String(y[0]) : y[0] === 0 ? "Before " + (y[1] + 1) : y[0] + "s" }
    function nextSort() { sort = (sort + 1) % sorts.length; restart() }
    function restart() { items = []; reload() }
    function pickFilter() {
        window.pick("Filter", [{ text: "Genre", detail: genre || "any", value: "genre" }, { text: "Year", detail: years ? span(years) : "any", value: "year" },
            { text: "Unwatched only", detail: unwatched ? "on" : "off", value: "unwatched" }].concat(filters.length ? [{ text: "Clear filters", value: "clear" }] : []),
            undefined, v => {
                if (v === "genre") pickGenre()
                else if (v === "year") pickDecade()
                else if (v === "unwatched") toggleUnwatched()
                else { genre = ""; years = null; unwatched = false; restart() }
            })
    }
    function toggleUnwatched() { unwatched = !unwatched; restart() }
    function pickGenre() {
        api.get("/catalog/filters?skip_technical=true&library_id=" + encodeURIComponent(libraryId), (ok, data, message) => {
            if (!root.visible || playback.active) return
            if (!ok) { window.say(message); return }
            window.pick("Genre", [{ text: "Any genre", value: "" }].concat(data.genres.map(g => ({ text: g, value: g }))), genre, g => { genre = g; restart() })
        })
    }
    function pickDecade() {
        const rows = [{ text: "Any year", value: 0 }]
        for (let d = Math.floor(new Date().getFullYear() / 10) * 10; d >= 1920; d -= 10) rows.push({ text: d + "s", value: d })
        rows.push({ text: "Before 1920", value: 1 })
        window.pick("Year", rows, years ? years[0] ? Math.floor(years[0] / 10) * 10 : 1 : 0, d => {
            if (d < 1920) { years = d ? [0, 1919] : null; restart() }
            else pickYear(d)
        })
    }
    function pickYear(decade) {
        const rows = [{ text: "All of the " + decade + "s", value: 0 }]
        for (let y = Math.min(decade + 9, new Date().getFullYear()); y >= decade; --y) rows.push({ text: String(y), value: y })
        window.pick("Year", rows, years && years[0] === years[1] ? years[0] : 0, y => { years = y ? [y, y] : [decade, decade + 9]; restart() })
    }
    readonly property var hints: (searching && field.input.activeFocus ? [["Enter", "To results"]] : [["h j k l", "Move"], ["Enter", "Open"]])
        .concat(sortable ? [["s", "Sort: " + sorts[sort][1]], ["f", "Filter"], ["u", unwatched ? "Show watched" : "Unwatched only"]] : []).concat([["Esc", "Back"]])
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
        if (genre) path += "&genre=" + encodeURIComponent(genre)
        if (years) path += "&year_min=" + years[0] + "&year_max=" + years[1]
        if (unwatched) path += "&groups=" + encodeURIComponent(JSON.stringify([{ match: "all", rules: [{ field: "watched", op: "is", value: false }] }]))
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
        Item {
            visible: !root.searching
            width: parent.width; height: 34
            Label { id: heading; anchors.verticalCenter: parent.verticalCenter; text: root.title; font.pixelSize: 22 }
            Label {
                anchors { left: heading.right; leftMargin: 18; right: buttons.left; rightMargin: 18; verticalCenter: parent.verticalCenter }
                text: root.filters.join("  ·  ")
                color: theme.accent
            }
            Row {
                id: buttons
                visible: root.sortable
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                spacing: 10
                Action { text: root.sorts[root.sort][1]; key: "s"; onActivated: root.nextSort() }
                Action { text: "Filter"; key: "f"; onActivated: root.pickFilter() }
            }
        }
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
            else if (event.text === "s" && root.sortable) root.nextSort()
            else if (event.text === "f" && root.sortable) root.pickFilter()
            else if (event.text === "u" && root.sortable) root.toggleUnwatched()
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
        text: root.error || (root.loading ? "Loading…" : root.searching ? "No matches." : root.filters.length ? "Nothing here matches the filters." : "Nothing here yet.")
    }
}
