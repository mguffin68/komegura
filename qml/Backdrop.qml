import QtQuick

// Artwork that fades into the theme's background.
Item {
    id: root
    property url source
    clip: true
    Image {
        id: image
        anchors.fill: parent
        source: root.source
        sourceSize.width: 1920
        fillMode: Image.PreserveAspectCrop
        verticalAlignment: Image.AlignTop
        asynchronous: true
        opacity: status === Image.Ready ? (theme.dark ? 0.55 : 0.4) : 0
        Behavior on opacity { NumberAnimation { duration: 200 } }
    }
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.rgba(theme.background.r, theme.background.g, theme.background.b, 0.25) }
            GradientStop { position: 1; color: theme.background }
        }
    }
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: theme.background }
            GradientStop { position: 0.75; color: Qt.rgba(theme.background.r, theme.background.g, theme.background.b, 0) }
        }
    }
}
