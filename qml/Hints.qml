import QtQuick

Row {
    id: root
    property var keys: []
    spacing: 20
    Repeater {
        model: root.keys
        Row {
            required property var modelData
            spacing: 7
            Label { text: modelData[0]; font.pixelSize: 12; color: theme.accent }
            Label { text: modelData[1]; font.pixelSize: 12; color: theme.muted }
        }
    }
}
