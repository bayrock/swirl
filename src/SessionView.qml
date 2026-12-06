import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as F

// The running (or opened) session: the numbers that decide whether a hunt is
// working, return per kill, and what came in.
ColumnLayout {
    id: view
    spacing: 14
    readonly property var s: backend.stats

    GridLayout {
        Layout.fillWidth: true
        columns: 6
        columnSpacing: 10
        rowSpacing: 10

        StatTile {
            label: qsTr("Return")
            value: s.hasCost ? F.percent(s.returnPercent) : "—"
            tone: !s.hasCost || s.cost === 0 ? "plain" : F.returnTone(s.returnPercent)
            hint: !s.hasCost ? qsTr("Set your loadout (S)")
                  : s.hasMarkup ? qsTr("%1 with markup").arg(F.percent(s.returnMu))
                  : qsTr("TT loot ÷ cost")
        }
        StatTile {
            label: qsTr("Net")
            value: s.hasCost ? F.signed(s.net) : "—"
            tone: !s.hasCost ? "plain" : s.net >= 0 ? "good" : "bad"
            hint: s.hasMarkup ? qsTr("%1 with markup").arg(F.signed(s.netMu)) : qsTr("PED, at TT value")
        }
        StatTile {
            label: qsTr("Loot (TT)")
            value: F.ped(s.loot)
            hint: qsTr("%1 PED per kill").arg(F.ped(s.lootPerKill))
        }
        StatTile {
            label: qsTr("Cost")
            value: s.hasCost ? F.ped(s.cost) : "—"
            hint: s.costPerHour > 0 ? qsTr("%1 PED/h").arg(F.ped(s.costPerHour, 0)) : ""
        }
        StatTile {
            label: qsTr("Kills")
            value: s.kills
            hint: s.mission > 0 ? qsTr("+%1 PED from missions").arg(F.ped(s.mission)) : qsTr("%1 shots").arg(s.shots)
        }
        StatTile {
            label: qsTr("Hit / Crit")
            value: F.ped(s.hitRate, 0) + "% / " + F.ped(s.critRate, 1) + "%"
            hint: s.damagePerPec > 0 ? qsTr("%1 damage per PEC").arg(F.ped(s.damagePerPec, 2)) : ""
        }
    }

    ReturnChart {
        Layout.fillWidth: true
        Layout.preferredHeight: 110
        values: backend.history
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 14

        Panel {
            title: qsTr("Loot")
            subtitle: backend.topLoot.length ? "" : qsTr("Nothing looted yet")
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 4
            model: backend.topLoot
            delegate: FeedRow {
                required property var modelData
                width: ListView.view.width
                label: modelData.item
                note: modelData.markup
                figure: F.ped(modelData.value)
                fraction: modelData.share
            }
        }
        Panel {
            title: qsTr("Skills")
            subtitle: backend.skills.length ? "" : qsTr("No gains yet")
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 3
            model: backend.skills
            delegate: FeedRow {
                required property var modelData
                width: ListView.view.width
                label: modelData.name
                figure: Number(modelData.amount).toLocaleString(Qt.locale(), 'f', 4)
                accent: modelData.attribute
            }
        }
        Panel {
            title: qsTr("Globals")
            subtitle: backend.globals.length ? "" : qsTr("Quiet so far")
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 4
            model: backend.globals
            delegate: FeedRow {
                required property var modelData
                width: ListView.view.width
                label: modelData.time + "  " + modelData.who + " · " + modelData.what
                figure: (modelData.hof ? "HoF " : "") + F.ped(modelData.ped, 0)
                accent: modelData.mine
            }
        }
    }
}
