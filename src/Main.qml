import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1100
    height: 720
    minimumWidth: 760
    minimumHeight: 520
    visible: true
    title: "Swirl"
    color: theme.background

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    readonly property var s: backend.stats
    readonly property int pad: 14

    function ped(value, digits) {
        return Number(value).toLocaleString(Qt.locale(), 'f', digits === undefined ? 2 : digits)
    }
    function signedPed(value) { return (value > 0 ? "+" : "") + ped(value) }

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Esc"; context: Qt.ApplicationShortcut; onActivated: { win.helpVisible = false; settings.close() } }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; enabled: !settings.opened; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; context: Qt.ApplicationShortcut; enabled: !settings.opened; onActivated: backend.toggle() }
    Shortcut { sequence: "S"; context: Qt.ApplicationShortcut; enabled: !settings.opened; onActivated: settings.open() }
    Shortcut { sequence: "R"; context: Qt.ApplicationShortcut; enabled: !settings.opened; onActivated: backend.refreshLogs() }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: win.pad
            spacing: win.pad

            // Header: state of tracking and the main action.
            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Rectangle {
                    width: 10; height: 10; radius: 5
                    color: backend.running ? theme.positive : theme.muted
                    SequentialAnimation on opacity {
                        running: backend.running
                        loops: Animation.Infinite
                        NumberAnimation { to: 0.35; duration: 900 }
                        NumberAnimation { to: 1; duration: 900 }
                    }
                }
                Label {
                    text: "Swirl"
                    font.pixelSize: 20
                    font.bold: true
                    color: theme.accent
                }
                Label {
                    Layout.fillWidth: true
                    text: backend.status
                    color: theme.muted
                    elide: Text.ElideRight
                }
                Label {
                    visible: s.hours > 0
                    text: qsTr("%1 h").arg(Number(s.hours).toLocaleString(Qt.locale(), 'f', 2))
                    color: theme.muted
                }
                Button {
                    text: backend.running ? qsTr("Stop") : qsTr("Start")
                    highlighted: !backend.running
                    onClicked: backend.toggle()
                }
                ToolButton {
                    text: qsTr("Settings")
                    onClicked: settings.open()
                }
            }

            // The numbers that decide whether a hunt is working.
            GridLayout {
                Layout.fillWidth: true
                columns: 6
                columnSpacing: 10
                rowSpacing: 10

                StatTile {
                    label: qsTr("Return")
                    value: s.hasCost ? ped(s.returnPercent, 1) + "%" : "—"
                    tone: !s.hasCost || s.cost === 0 ? "plain" : s.returnPercent >= 100 ? "good" : s.returnPercent >= 90 ? "plain" : "bad"
                    hint: s.hasCost ? qsTr("TT loot ÷ cost") : qsTr("Set cost per shot (S)")
                }
                StatTile {
                    label: qsTr("Net")
                    value: s.hasCost ? signedPed(s.net) : "—"
                    tone: !s.hasCost ? "plain" : s.net >= 0 ? "good" : "bad"
                    hint: qsTr("PED, before markup")
                }
                StatTile { label: qsTr("Loot (TT)"); value: ped(s.loot); hint: qsTr("%1 PED per kill").arg(ped(s.lootPerKill)) }
                StatTile { label: qsTr("Cost"); value: s.hasCost ? ped(s.cost) : "—"; hint: s.costPerHour > 0 ? qsTr("%1 PED/h").arg(ped(s.costPerHour, 0)) : "" }
                StatTile { label: qsTr("Kills"); value: s.kills; hint: qsTr("%1 shots").arg(s.shots) }
                StatTile {
                    label: qsTr("Hit / Crit")
                    value: ped(s.hitRate, 0) + "% / " + ped(s.critRate, 1) + "%"
                    hint: s.damagePerPec > 0 ? qsTr("%1 damage per PEC").arg(ped(s.damagePerPec, 2)) : ""
                }
            }

            ReturnChart {
                Layout.fillWidth: true
                Layout.preferredHeight: 110
                values: backend.history
            }

            // Three feeds side by side.
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: win.pad

                Panel {
                    title: qsTr("Loot")
                    subtitle: backend.recentLoot.length ? "" : qsTr("Nothing looted yet")
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 4
                    model: backend.topLoot
                    delegate: FeedRow {
                        required property var modelData
                        width: ListView.view.width
                        label: modelData.item
                        figure: ped(modelData.value)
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
                        figure: (modelData.hof ? "HoF " : "") + ped(modelData.ped, 0)
                        accent: modelData.mine
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                text: backend.logPath ? backend.logPath : qsTr("No chat.log selected")
                color: theme.muted
                font.pixelSize: 11
                elide: Text.ElideMiddle
            }
        }
    }

    SettingsPanel { id: settings }

    HelpOverlay {
        anchors.fill: parent
        visible: win.helpVisible
        onDismissed: win.helpVisible = false
    }
}
