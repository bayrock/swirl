import QtQuick
import QtQuick.Controls

// A compact text box for editing a value inside a table row, without the
// floating label a Material TextField adds.
Rectangle {
    id: box
    property alias text: input.text
    property string placeholder
    property bool bad: false
    signal edited()

    implicitWidth: 110
    implicitHeight: 28
    radius: Math.min(4, theme.radius)
    color: theme.background
    border.width: 1
    border.color: box.bad ? theme.negative : input.activeFocus ? theme.accent : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.35)

    TextInput {
        id: input
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        verticalAlignment: TextInput.AlignVCenter
        color: theme.foreground
        selectionColor: theme.accent
        selectedTextColor: theme.accentForeground
        selectByMouse: true
        clip: true
        font.pixelSize: 13
        onEditingFinished: box.edited()
        // TextInput has cursorVisible, which tells the window a field is
        // being typed in, so single-key shortcuts stay out of the way.
    }
    Label {
        anchors.fill: input
        verticalAlignment: Text.AlignVCenter
        visible: input.text.length === 0 && !input.activeFocus
        text: box.placeholder
        color: theme.muted
        font.pixelSize: 12
        font.italic: true
    }
}
