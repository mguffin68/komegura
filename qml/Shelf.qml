import QtQuick

Column {
    id: root
    property string title
    property var items: []
    property bool current: false
    // Not called index: a shelf made by a Repeater gets its own row number under
    // that name, which would hide this one.
    property alias selected: list.currentIndex
    property bool wide: false
    readonly property real pictureWidth: wide ? 320 : 180
    signal activated(var item)
    signal hovered()
    spacing: 12
    function move(step) {
        list.highlightFollowsCurrentItem = true
        list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex + step))
    }
    Label {
        x: 32
        text: root.title
        color: root.current ? theme.foreground : theme.muted
    }
    ListView {
        id: list
        width: root.width
        height: Math.round(root.pictureWidth * (root.wide ? 9 / 16 : 1.5)) + 52
        orientation: ListView.Horizontal
        spacing: 18
        leftMargin: 32; rightMargin: 32; topMargin: 4
        model: root.items
        highlightMoveDuration: 140
        preferredHighlightBegin: 32
        preferredHighlightEnd: width - 32
        highlightRangeMode: ListView.ApplyRange
        boundsBehavior: Flickable.StopAtBounds
        delegate: Card {
            required property var modelData
            required property int index
            item: modelData
            wide: root.wide
            pictureWidth: root.pictureWidth
            current: root.current && ListView.isCurrentItem
            // Pointing at a poster must not scroll it away from the pointer.
            onHovered: { list.highlightFollowsCurrentItem = false; list.currentIndex = index; root.hovered() }
            onActivated: root.activated(modelData)
        }
    }
}
