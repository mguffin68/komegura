import QtQuick
import "format.js" as F

Item {
    id: root
    property var item: ({})
    property bool current: false
    property bool wide: false
    property real pictureWidth: 180
    signal activated()
    signal hovered()
    width: pictureWidth
    height: picture.height + 46
    Accessible.role: Accessible.ListItem
    Accessible.name: F.heading(item) + " " + F.detail(item) + (item.user_state && item.user_state.played ? ", watched" : "")

    Rectangle {
        id: picture
        width: root.pictureWidth
        height: Math.round(width * (root.wide ? 9 / 16 : 1.5))
        color: theme.surface
        Image {
            id: image
            anchors.fill: parent
            source: api.image(root.wide ? F.wide(root.item) : F.poster(root.item))
            sourceSize.width: Math.ceil(width * Screen.devicePixelRatio)
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
        }
        Label {
            visible: image.status !== Image.Ready
            anchors { fill: parent; margins: 10 }
            text: F.heading(root.item)
            wrapMode: Text.Wrap
            color: theme.muted
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignHCenter
        }
        // Watched, or how many episodes are left.
        Rectangle {
            readonly property var mine: root.item.user_state || ({})
            // Something being watched again is in progress, not done.
            readonly property bool played: !!mine.played && F.progress(root.item) === 0
            readonly property int remaining: played ? 0 : mine.unplayed_count || 0
            visible: played || remaining > 0
            anchors { right: parent.right; top: parent.top; margins: 6 }
            width: Math.max(height, state_.implicitWidth + 10); height: 22
            radius: theme.radius
            color: played ? theme.accent : theme.background
            Label { id: state_; anchors.centerIn: parent; text: parent.played ? "✓" : parent.remaining; font.pixelSize: 12
                color: parent.played ? theme.onAccent : theme.foreground }
        }
        Rectangle {
            readonly property real amount: F.progress(root.item)
            visible: amount > 0
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 4
            color: theme.background
            Rectangle { width: parent.width * parent.amount; height: parent.height; color: theme.accent }
        }
    }
    // Drawn outside the picture so the artwork is never covered.
    Rectangle {
        visible: root.current
        anchors { fill: picture; margins: -4 }
        color: "transparent"
        radius: theme.radius
        border { width: 2; color: theme.accent }
    }
    Label {
        id: name
        anchors { top: picture.bottom; topMargin: 9; left: parent.left; right: parent.right }
        text: F.heading(root.item)
        font.pixelSize: 13
        color: root.current ? theme.accent : theme.foreground
    }
    Label {
        anchors { top: name.bottom; topMargin: 1; left: parent.left; right: quality.left; rightMargin: 8 }
        text: F.detail(root.item)
        font.pixelSize: 12
        color: theme.muted
    }
    Label {
        id: quality
        anchors { top: name.bottom; topMargin: 1; right: parent.right }
        text: F.quality(root.item).join(" ")
        font.pixelSize: 12
        color: theme.muted
    }
    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onPositionChanged: mouse => { if (window.pointed(mouseArea, mouse)) root.hovered() }
        onClicked: root.activated()
    }
}
