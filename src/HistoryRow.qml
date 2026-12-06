import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as F

// One saved session as a table row, or the column titles when `header`.
Item {
    id: item
    property var row: ({})
    property bool header: false
    property bool current: false
    signal open()
    signal remove()

    implicitHeight: header ? 22 : 34

    Rectangle {
        anchors.fill: parent
        radius: Math.min(4, theme.radius)
        color: theme.accent
        opacity: item.current ? 0.18 : hover.hovered && !item.header ? 0.08 : 0
    }
    HoverHandler { id: hover }
    TapHandler {
        enabled: !item.header && !backend.running
        onTapped: item.open()
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 2
        spacing: 10

        component Cell: Label {
            property bool number: true
            horizontalAlignment: number ? Text.AlignRight : Text.AlignLeft
            elide: Text.ElideRight
            color: item.header ? theme.muted : theme.foreground
            font.pixelSize: item.header ? 11 : 13
            font.family: number && !item.header ? "monospace" : Qt.application.font.family
        }

        Cell { number: false; Layout.preferredWidth: 130; text: item.header ? qsTr("Started") : row.date + "  " + row.time }
        Cell { Layout.preferredWidth: 50; text: item.header ? qsTr("Hours") : F.ped(row.hours, 2) }
        Cell { Layout.preferredWidth: 50; text: item.header ? qsTr("Kills") : row.kills }
        Cell { Layout.preferredWidth: 80; text: item.header ? qsTr("Loot") : F.ped(row.loot) }
        Cell { Layout.preferredWidth: 80; text: item.header ? qsTr("Cost") : F.ped(row.cost) }
        Cell {
            Layout.preferredWidth: 70
            text: item.header ? qsTr("Return") : row.cost > 0 ? F.percent(row.returnPercent) : "—"
            color: item.header || !(row.cost > 0) ? (item.header ? theme.muted : theme.foreground)
                   : row.returnPercent >= 100 ? theme.positive : row.returnPercent < 90 ? theme.negative : theme.foreground
        }
        Cell { Layout.preferredWidth: 80; text: item.header ? qsTr("With MU") : row.cost > 0 ? F.percent(row.returnMu) : "—" }
        Cell {
            Layout.preferredWidth: 80
            text: item.header ? qsTr("Net") : F.signed(row.netMu)
            color: item.header ? theme.muted : row.netMu >= 0 ? theme.positive : theme.negative
        }
        Cell {
            number: false
            Layout.fillWidth: true
            text: item.header ? qsTr("Loadout") : row.loadout || ""
            color: theme.muted
            font.pixelSize: 11
        }
        ToolButton {
            visible: !item.header
            enabled: !backend.running || !item.current
            text: "×"
            font.pixelSize: 16
            implicitWidth: 32
            implicitHeight: 32
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Delete this session")
            onClicked: item.remove()
        }
        Item { visible: item.header; Layout.preferredWidth: 32 }
    }
}
