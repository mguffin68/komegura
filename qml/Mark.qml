import QtQuick

// The ear of wheat from the app's icon, in the theme's colour.
Canvas {
    id: root
    width: 28; height: 28
    readonly property color ink: theme.accent
    onInkChanged: requestPaint()
    onPaint: {
        const c = getContext("2d")
        c.reset()
        c.scale(width / 118, height / 118)
        c.translate(-5, -10)
        // The same outline as in packaging/komegura.svg.
        c.path = "M64 12C75 22 75 36 64 46C53 36 53 22 64 12ZM62 68C44 68 34 58 34 40C52 40 62 50 62 68ZM66 68C84 68 94 58 94 40C76 40 66 50 66 68ZM62 90C44 90 34 80 34 62C52 62 62 72 62 90ZM66 90C84 90 94 80 94 62C76 62 66 72 66 90ZM62 112C44 112 34 102 34 84C52 84 62 94 62 112ZM66 112C84 112 94 102 94 84C76 84 66 94 66 112ZM62 108H66V126H62Z"
        c.fillStyle = ink
        c.fill()
    }
}
