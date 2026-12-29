import QtQuick

Rectangle {
    id: root
    property alias text: input.text
    property alias input: input
    property string placeholder
    property bool secret: false
    signal accepted()
    implicitHeight: 40
    radius: theme.radius
    color: theme.surface
    border.width: 1
    border.color: input.activeFocus ? theme.accent : theme.line
    TextInput {
        id: input
        anchors { fill: parent; leftMargin: 12; rightMargin: 12 }
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        color: theme.foreground
        selectionColor: theme.accent
        selectedTextColor: theme.onAccent
        font.family: theme.font
        font.pixelSize: 15
        echoMode: root.secret ? TextInput.Password : TextInput.Normal
        inputMethodHints: root.secret ? Qt.ImhSensitiveData | Qt.ImhNoPredictiveText : Qt.ImhNoAutoUppercase
        onAccepted: root.accepted()
        Accessible.name: root.placeholder
        Label {
            anchors.verticalCenter: parent.verticalCenter
            visible: input.text === "" && input.preeditText === ""
            text: root.placeholder
            color: theme.muted
            font.pixelSize: 15
        }
    }
}
