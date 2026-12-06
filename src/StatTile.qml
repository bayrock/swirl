import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One number with its label: the dashboard's basic unit.
Rectangle {
    id: tile
    property string label
    property var value
    property string hint
    property string tone: "plain" // "good", "bad" or "plain"

    Layout.fillWidth: true
    implicitHeight: 84
    radius: theme.radius
    color: theme.surface

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 2

        Label {
            text: tile.label
            color: theme.muted
            font.pixelSize: 12
        }
        Label {
            Layout.fillWidth: true
            text: tile.value
            Layout.preferredHeight: 30
            font.pixelSize: 24
            font.bold: true
            // Shrinks long values (e.g. "89% / 12%") rather than cutting them.
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 13
            verticalAlignment: Text.AlignVCenter
            color: tile.tone === "good" ? theme.positive : tile.tone === "bad" ? theme.negative : theme.foreground
        }
        Label {
            Layout.fillWidth: true
            text: tile.hint
            visible: text.length > 0
            color: theme.muted
            font.pixelSize: 11
            elide: Text.ElideRight
        }
    }
}
