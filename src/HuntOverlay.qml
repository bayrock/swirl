import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as F

// The few numbers worth seeing mid-fight, small enough to sit in a corner of
// the game. Shown and placed by the Overlay class; it never takes input.
Window {
    id: win
    width: 250
    height: box.implicitHeight
    color: "transparent"
    title: "Swirl overlay"
    readonly property var s: backend.stats

    Rectangle {
        id: box
        anchors.fill: parent
        implicitHeight: content.implicitHeight + 20
        radius: theme.radius
        color: Qt.rgba(theme.background.r, theme.background.g, theme.background.b, 0.86)
        border.width: 1
        border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.5)

        ColumnLayout {
            id: content
            anchors.fill: parent
            anchors.margins: 10
            spacing: 2

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Rectangle {
                    width: 8; height: 8; radius: 4
                    color: backend.running ? theme.positive : theme.muted
                }
                Label {
                    Layout.fillWidth: true
                    text: s.hasCost ? F.percent(s.returnPercent) : qsTr("No cost set")
                    font.pixelSize: 22
                    font.bold: true
                    color: !s.hasCost || s.cost === 0 ? theme.foreground
                           : s.returnPercent >= 100 ? theme.positive : s.returnPercent >= 90 ? theme.foreground : theme.negative
                }
                Label {
                    visible: s.hasMarkup && s.hasCost
                    text: qsTr("%1 MU").arg(F.percent(s.returnMu))
                    color: theme.muted
                    font.pixelSize: 12
                }
            }
            Label {
                text: qsTr("Net %1 · Loot %2 · %3 kills").arg(F.signed(s.net)).arg(F.ped(s.loot)).arg(s.kills)
                color: theme.foreground
                font.pixelSize: 12
            }
            Label {
                visible: backend.recentLoot.length > 0
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: backend.recentLoot.length
                      ? qsTr("Last: %1 %2").arg(backend.recentLoot[0].item).arg(F.ped(backend.recentLoot[0].value))
                      : ""
                color: theme.muted
                font.pixelSize: 11
            }
            Label {
                visible: s.stopLoss > 0 && s.weekNet < 0
                text: qsTr("Week %1 of -%2").arg(F.ped(s.weekNet, 0)).arg(F.ped(s.stopLoss, 0))
                color: s.overStopLoss ? theme.negative : theme.muted
                font.pixelSize: 11
            }
        }
    }
}
