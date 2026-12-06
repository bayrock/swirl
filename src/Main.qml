import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Format.js" as F

ApplicationWindow {
    id: win
    width: 1100
    height: 720
    minimumWidth: 820
    minimumHeight: 540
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
    // Single-key shortcuts stay quiet while a text field has the keyboard,
    // so typing an item name doesn't open Settings or quit.
    readonly property bool typing: activeFocusItem !== null && activeFocusItem.cursorVisible !== undefined
    readonly property bool keysFree: !typing && !settings.opened

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; enabled: !win.typing; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut {
        sequence: "Esc"
        context: Qt.ApplicationShortcut
        onActivated: {
            win.helpVisible = false
            if (win.typing)
                win.contentItem.forceActiveFocus()
            else
                settings.close()
        }
    }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; enabled: win.keysFree; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; context: Qt.ApplicationShortcut; enabled: win.keysFree; onActivated: backend.toggle() }
    Shortcut { sequence: "S"; context: Qt.ApplicationShortcut; enabled: win.keysFree; onActivated: settings.open() }
    Shortcut { sequence: "R"; context: Qt.ApplicationShortcut; enabled: win.keysFree; onActivated: backend.refreshLogs() }
    Shortcut { sequence: "O"; context: Qt.ApplicationShortcut; enabled: win.keysFree; onActivated: hud.toggle() }
    Shortcut { sequence: "1"; context: Qt.ApplicationShortcut; enabled: win.keysFree; onActivated: tabs.currentIndex = 0 }
    Shortcut { sequence: "2"; context: Qt.ApplicationShortcut; enabled: win.keysFree; onActivated: tabs.currentIndex = 1 }
    Shortcut { sequence: "3"; context: Qt.ApplicationShortcut; enabled: win.keysFree; onActivated: tabs.currentIndex = 2 }
    Shortcut { sequence: "4"; context: Qt.ApplicationShortcut; enabled: win.keysFree; onActivated: tabs.currentIndex = 3 }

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
                // The plan's weekly stop-loss, always in sight.
                Label {
                    visible: s.stopLoss > 0 && s.weekNet !== 0
                    text: qsTr("Week %1 / -%2").arg(F.signed(s.weekNet, 0)).arg(F.ped(s.stopLoss, 0))
                    color: s.overStopLoss ? theme.negative : s.weekNet >= 0 ? theme.positive : theme.muted
                    font.bold: s.overStopLoss
                    ToolTip.visible: weekHover.hovered
                    ToolTip.text: s.overStopLoss ? qsTr("This week's loss has reached your stop-loss. Stop hunting until Monday.")
                                                 : qsTr("Net this week with markup, against your stop-loss")
                    HoverHandler { id: weekHover }
                }
                Label {
                    visible: s.hours > 0
                    text: qsTr("%1 h").arg(F.ped(s.hours, 2))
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

            TabBar {
                id: tabs
                objectName: "tabs"
                Layout.fillWidth: true
                background: null
                TabButton { text: qsTr("Session"); width: implicitWidth + 24 }
                TabButton { text: qsTr("History"); width: implicitWidth + 24 }
                TabButton { text: qsTr("Skills"); width: implicitWidth + 24 }
                TabButton { text: qsTr("Markup"); width: implicitWidth + 24 }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: tabs.currentIndex

                SessionView {}
                HistoryView { onOpened: tabs.currentIndex = 0 }
                SkillsView {}
                MarkupView {}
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

    SettingsPanel { id: settings; objectName: "settings" }

    HelpOverlay {
        anchors.fill: parent
        visible: win.helpVisible
        onDismissed: win.helpVisible = false
    }
}
