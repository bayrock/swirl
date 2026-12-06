import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Format.js" as F

// Every saved session, newest first, with the totals across all of them.
// Markup is applied with today's entries, so old hunts are valued the same
// way as new ones.
ColumnLayout {
    id: view
    spacing: 14
    readonly property var t: backend.totals
    signal opened()

    GridLayout {
        Layout.fillWidth: true
        columns: 6
        columnSpacing: 10
        rowSpacing: 10

        StatTile {
            label: qsTr("Sessions")
            value: t.sessions || 0
            hint: qsTr("%1 h, %2 kills").arg(F.ped(t.hours, 1)).arg(t.kills || 0)
        }
        StatTile {
            label: qsTr("Return")
            value: t.cost > 0 ? F.percent(t.returnPercent) : "—"
            tone: t.cost > 0 ? F.returnTone(t.returnPercent) : "plain"
            hint: qsTr("TT, all sessions")
        }
        StatTile {
            label: qsTr("With markup")
            value: t.cost > 0 ? F.percent(t.returnMu) : "—"
            tone: t.cost > 0 ? F.returnTone(t.returnMu) : "plain"
            hint: qsTr("%1 PED net").arg(F.signed(t.netMu))
        }
        StatTile {
            label: qsTr("Cost")
            value: F.ped(t.cost, 0)
            hint: qsTr("Loot %1 PED").arg(F.ped(t.loot, 0))
        }
        StatTile {
            label: qsTr("Missions")
            value: F.ped(t.mission, 0)
            hint: qsTr("PED, not counted as loot")
        }
        StatTile {
            label: qsTr("This week")
            value: F.signed(t.weekNet, 0)
            tone: backend.stopLoss > 0 && t.weekNet <= -backend.stopLoss ? "bad" : t.weekNet >= 0 ? "good" : "plain"
            hint: backend.stopLoss > 0 ? qsTr("Stop at -%1 PED").arg(F.ped(backend.stopLoss, 0)) : qsTr("PED with markup")
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.fillHeight: true
        radius: theme.radius
        color: theme.surface

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 6

            // Column titles, sized like the rows below.
            HistoryRow {
                Layout.fillWidth: true
                header: true
            }

            ListView {
                id: list
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                model: backend.sessionList
                delegate: HistoryRow {
                    required property var modelData
                    width: ListView.view.width
                    row: modelData
                    current: modelData.id === backend.viewing
                    onOpen: {
                        if (backend.openSession(modelData.id))
                            view.opened()
                    }
                    onRemove: {
                        confirm.sessionId = modelData.id
                        confirm.label = modelData.date + " " + modelData.time
                        confirm.open()
                    }
                }

                Label {
                    anchors.centerIn: parent
                    visible: list.count === 0
                    width: parent.width - 40
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: qsTr("Sessions appear here when you stop them. Press Space to start one.")
                    color: theme.muted
                }
            }
        }
    }

    Dialog {
        id: confirm
        property var sessionId: 0
        property string label
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: qsTr("Delete the session from %1?").arg(label)
        standardButtons: Dialog.Cancel | Dialog.Discard
        Material.roundedScale: theme.radius
        Material.background: theme.surface
        background: Rectangle {
            color: theme.surface
            radius: theme.radius
        }
        Label {
            text: qsTr("Its events are removed from the history. This can't be undone.")
            color: theme.muted
            wrapMode: Text.WordWrap
        }
        onDiscarded: {
            backend.deleteSession(sessionId)
            close()
        }
    }
}
