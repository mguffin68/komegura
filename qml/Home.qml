import QtQuick
import "keys.js" as K
import "format.js" as F

FocusScope {
    id: root
    property var sections: []
    property int row: 0
    property string error
    property bool loading: true
    property var selected: null
    readonly property bool roomy: height > 620
    readonly property var hints: [["h j k l", "Move"], ["Enter", "Open"], ["p", "Play"], ["/", "Search"], ["?", "All keys"]]
    Component.onCompleted: reload()
    function reload() {
        loading = sections.length === 0; error = ""
        const px = Math.ceil(180 * Screen.devicePixelRatio)
        api.get("/home/sections?item_limit=30&poster_width=" + px + "&backdrop_width=1920", (ok, data, message) => {
            loading = false
            if (!ok) { error = message; return }
            const at = shelves.itemAt(row) ? shelves.itemAt(row).selected : 0
            // Books, manga and collection tiles have no page here yet.
            sections = data.sections.map(s => ({ title: s.title, wide: s.section_type === "continue_watching",
                items: s.items.filter(i => ["movie", "series", "episode", "season"].includes(i.type)) }))
                .filter(s => s.items.length > 0)
            row = Math.min(row, Math.max(0, sections.length - 1))
            if (shelves.itemAt(row)) shelves.itemAt(row).selected = Math.min(at, sections[row].items.length - 1)
            refresh()
        })
    }
    function refresh() {
        const s = shelves.itemAt(row)
        selected = s && s.items[s.selected] ? s.items[s.selected] : null
    }
    function show(i) {
        row = Math.max(0, Math.min(sections.length - 1, i))
        const s = shelves.itemAt(row)
        if (s) flick.contentY = Math.max(0, Math.min(s.y, flick.contentHeight - flick.height))
        refresh()
    }
    function playable(item) { return item.type === "movie" || item.type === "episode" ? item.content_id : item.play_content_id }
    Keys.onPressed: event => {
        const d = K.direction(event), s = shelves.itemAt(row)
        if (!s) return
        if (d === "down") show(row + 1)
        else if (d === "up") show(row - 1)
        else if (d === "left" || d === "right") { s.move(d === "left" ? -1 : 1); refresh() }
        else if (d === "ok" && selected) window.openItem(selected)
        else if (event.text === "p" && selected && playable(selected)) playback.play(playable(selected))
        else return
        event.accepted = true
    }
    Backdrop {
        width: parent.width
        height: Math.min(parent.height * 0.55, 460)
        visible: root.roomy
        source: api.image(F.backdrop(root.selected))
    }
    Column {
        id: hero
        visible: root.roomy && root.selected
        x: 32; y: 26
        width: Math.min(parent.width - 64, 640)
        spacing: 8
        Label { width: parent.width; text: F.heading(root.selected); font.pixelSize: 28 }
        Label { width: parent.width; visible: text !== ""; color: theme.muted
            text: root.selected && root.selected.type === "episode" ? F.detail(root.selected) : F.meta(root.selected) }
        Label { width: parent.width; text: root.selected ? root.selected.overview || "" : ""
            wrapMode: Text.Wrap; maximumLineCount: 3; lineHeight: 1.3 }
    }
    Flickable {
        id: flick
        anchors { fill: parent; topMargin: root.roomy ? 200 : 16 }
        contentHeight: column.height + 24
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Behavior on contentY { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        Column {
            id: column
            width: parent.width
            spacing: 22
            Repeater {
                id: shelves
                model: root.sections
                Shelf {
                    required property var modelData
                    required property int index
                    width: column.width
                    title: modelData.title
                    wide: modelData.wide
                    items: modelData.items
                    current: root.row === index
                    onHovered: { root.row = index; root.refresh() }
                    onActivated: item => window.openItem(item)
                }
            }
        }
    }
    Label {
        anchors.centerIn: parent
        width: parent.width - 64
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        visible: root.sections.length === 0
        color: root.error ? theme.red : theme.muted
        text: root.error ? root.error + "\n\nPress Ctrl R to try again." : root.loading ? "Loading…" : "Nothing here yet. Press 1 to browse your first library."
    }
}
