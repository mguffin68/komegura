import QtQuick

// Pictures of the cast and then the crew, in one row.
Column {
    id: root
    property var item: null
    property bool current: false
    readonly property var people: {
        const cast = item && item.cast || [], crew = item && item.crew || []
        const makers = []
        for (const p of crew) {
            const id = p.person_id || p.name, job = p.job === "Unknown" ? "" : p.job || ""
            // Someone with several jobs appears once.
            const same = makers.find(m => m.id === id)
            if (!same) makers.push({ id: id, name: p.name, photo: p.photo_url || "", jobs: [job] })
            else if (!same.jobs.includes(job)) same.jobs.push(job)
        }
        return cast.map(p => ({ name: p.name, photo: p.photo_url || "", role: p.character || "" }))
            .concat(makers.map(m => ({ name: m.name, photo: m.photo, role: m.jobs.filter(j => j).join(", ") })))
    }
    signal hovered()
    spacing: 8
    function move(step) {
        list.highlightFollowsCurrentItem = true
        list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex + step))
    }
    // A reload brings new picture links; the row stays where it was.
    onPeopleChanged: {
        const x = list.contentX, at = list.currentIndex, count = list.count
        list.model = people
        if (count !== people.length) return
        list.currentIndex = at
        list.contentX = x
    }
    Label { x: 32; text: "Cast and crew"; color: root.current ? theme.foreground : theme.muted }
    ListView {
        id: list
        width: root.width
        height: 172
        orientation: ListView.Horizontal
        spacing: 16
        leftMargin: 32; rightMargin: 32; topMargin: 4
        clip: true
        highlightMoveDuration: 140
        preferredHighlightBegin: 32
        preferredHighlightEnd: width - 32
        highlightRangeMode: ListView.ApplyRange
        boundsBehavior: Flickable.StopAtBounds
        // An ordinary mouse wheel only turns up and down.
        WheelHandler {
            orientation: Qt.Vertical
            onWheel: event => {
                list.highlightFollowsCurrentItem = false
                const first = list.originX - list.leftMargin
                const last = Math.max(first, list.originX + list.contentWidth + list.rightMargin - list.width)
                list.contentX = Math.max(first, Math.min(last, list.contentX - event.angleDelta.y))
            }
        }
        delegate: Item {
            id: person
            required property var modelData
            required property int index
            readonly property bool here: root.current && ListView.isCurrentItem
            width: 116; height: 168
            Accessible.role: Accessible.ListItem
            Accessible.name: modelData.name + (modelData.role ? ", " + modelData.role : "")
            Rectangle {
                id: picture
                width: parent.width; height: 124
                color: theme.surface
                Label {
                    anchors.centerIn: parent
                    visible: photo.status !== Image.Ready
                    text: person.modelData.name.split(" ").filter(w => w).map(w => w.charAt(0)).slice(0, 2).join("")
                    font.pixelSize: 26
                    color: theme.muted
                }
                Image {
                    id: photo
                    anchors.fill: parent
                    source: api.image(person.modelData.photo)
                    sourceSize.width: Math.ceil(width * Screen.devicePixelRatio)
                    fillMode: Image.PreserveAspectCrop
                    verticalAlignment: Image.AlignTop
                    asynchronous: true
                }
            }
            Rectangle {
                visible: person.here
                anchors { fill: picture; margins: -4 }
                color: "transparent"
                radius: theme.radius
                border { width: 2; color: theme.accent }
            }
            Label {
                id: name
                anchors { top: picture.bottom; topMargin: 7 }
                width: parent.width
                text: person.modelData.name
                font.pixelSize: 12
                color: person.here ? theme.accent : theme.foreground
            }
            Label {
                anchors { top: name.bottom; topMargin: 1 }
                width: parent.width
                text: person.modelData.role
                font.pixelSize: 12
                color: theme.muted
            }
            MouseArea {
                id: mouseArea
                anchors.fill: parent
                hoverEnabled: true
                // Pointing at a picture must not scroll it away from the pointer.
                onPositionChanged: mouse => {
                    if (!window.pointed(mouseArea, mouse)) return
                    list.highlightFollowsCurrentItem = false
                    list.currentIndex = person.index
                    root.hovered()
                }
            }
        }
    }
}
