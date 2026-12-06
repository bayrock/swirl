import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A titled, scrolling list on a surface.
Rectangle {
    id: panel
    property string title
    property string subtitle
    property alias model: list.model
    property alias delegate: list.delegate

    radius: theme.radius
    color: theme.surface

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        Label {
            text: panel.title
            font.pixelSize: 14
            font.bold: true
            color: theme.foreground
        }
        Label {
            visible: panel.subtitle.length > 0
            text: panel.subtitle
            color: theme.muted
            font.pixelSize: 12
        }
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 2
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
        }
    }
}
