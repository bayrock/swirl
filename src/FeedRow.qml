import QtQuick
import QtQuick.Controls

// A row with a name on one side and a number on the other, optionally with a
// bar behind it showing its share of the whole.
Item {
    id: row
    property string label
    property string figure
    property string note
    property real fraction: 0
    property bool accent: false

    implicitHeight: 24

    Rectangle {
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        height: parent.height - 4
        width: parent.width * Math.max(0, Math.min(1, row.fraction))
        radius: Math.min(4, theme.radius)
        color: theme.accent
        opacity: 0.16
        visible: row.fraction > 0
    }
    Label {
        anchors.left: parent.left
        anchors.leftMargin: 6
        anchors.right: noteLabel.left
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        text: row.label
        elide: Text.ElideRight
        color: row.accent ? theme.accent : theme.foreground
        font.pixelSize: 13
    }
    Label {
        id: noteLabel
        anchors.right: value.left
        anchors.rightMargin: row.note.length ? 10 : 0
        anchors.verticalCenter: parent.verticalCenter
        text: row.note
        color: theme.muted
        font.pixelSize: 11
    }
    Label {
        id: value
        anchors.right: parent.right
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        text: row.figure
        color: row.accent ? theme.accent : theme.muted
        font.pixelSize: 13
        font.family: "monospace"
    }
}
