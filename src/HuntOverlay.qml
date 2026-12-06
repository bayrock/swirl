import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as F

// The few numbers worth seeing mid-fight, laid out like the main window's
// tiles but small enough to sit in a corner of the game. Shown and placed by
// the Overlay class; it never takes input.
Window {
    id: win
    width: 288
    height: box.implicitHeight
    color: "transparent"
    title: "Swirl overlay"

    readonly property var s: backend.stats
    readonly property bool hasNumbers: s.hasCost && s.cost > 0
    readonly property var lastLoot: backend.recentLoot.length ? backend.recentLoot[0] : null
    // How much of the weekly stop-loss this week's losses have used.
    readonly property real weekUsed: s.stopLoss > 0 ? Math.max(0, Math.min(1, -s.weekNet / s.stopLoss)) : 0

    function toneColor(tone) {
        return tone === "good" ? theme.positive : tone === "bad" ? theme.negative : theme.foreground
    }

    component Caption: Label {
        color: theme.muted
        font.pixelSize: 10
        font.capitalization: Font.AllUppercase
        font.letterSpacing: 0.6
    }
    component Small: Label {
        color: theme.muted
        font.pixelSize: 11
    }
    // One of the three figures along the bottom.
    component Figure: ColumnLayout {
        property string caption
        property string value
        spacing: 0
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Caption { Layout.fillWidth: true; text: parent.caption }
        Label {
            Layout.fillWidth: true
            text: parent.value
            color: theme.foreground
            font.pixelSize: 13
            font.bold: true
            font.family: "monospace"
        }
    }

    Rectangle {
        id: box
        anchors.fill: parent
        implicitHeight: content.implicitHeight + 24
        radius: theme.radius
        // A little see-through, so the game still shows at the edges.
        color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.93)
        border.width: 1
        border.color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.35)

        ColumnLayout {
            id: content
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8

            // Which app this is, whether it is tracking, and for how long.
            RowLayout {
                Layout.fillWidth: true
                spacing: 7
                Rectangle {
                    width: 8; height: 8; radius: 4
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
                    color: theme.accent
                    font.pixelSize: 13
                    font.bold: true
                }
                Small {
                    Layout.fillWidth: true
                    text: backend.running ? "" : qsTr("not tracking")
                }
                Small {
                    visible: s.hours > 0
                    text: qsTr("%1 h").arg(F.ped(s.hours, 2))
                }
            }

            // Return and net, the two numbers that matter, side by side.
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    spacing: 0
                    Caption { Layout.fillWidth: true; text: qsTr("Return") }
                    Label {
                        Layout.fillWidth: true
                        text: win.hasNumbers ? F.percent(s.returnPercent) : "–"
                        // A bold dash this size reads as a bar, so "no value
                        // yet" is light and muted instead.
                        color: win.hasNumbers ? win.toneColor(F.returnTone(s.returnPercent)) : theme.muted
                        font.pixelSize: 26
                        font.bold: win.hasNumbers
                    }
                    Small {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: !s.hasCost ? qsTr("Set your loadout (S)")
                              : s.hasMarkup && win.hasNumbers ? qsTr("%1 with markup").arg(F.percent(s.returnMu))
                              : qsTr("TT value")
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    spacing: 0
                    Caption { Layout.fillWidth: true; text: qsTr("Net") }
                    Label {
                        Layout.fillWidth: true
                        text: win.hasNumbers ? F.signed(s.net) : "–"
                        color: !win.hasNumbers ? theme.muted : s.net >= 0 ? theme.positive : theme.negative
                        font.pixelSize: 26
                        font.bold: win.hasNumbers
                    }
                    Small {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: s.hasMarkup && win.hasNumbers ? qsTr("%1 with markup").arg(F.signed(s.netMu)) : qsTr("PED")
                    }
                }
            }

            // Return after each kill, with break-even dashed, as in the app.
            Canvas {
                id: chart
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                visible: backend.history.length >= 2
                property var values: backend.history
                onValuesChanged: requestPaint()
                onWidthChanged: requestPaint()
                Connections {
                    target: theme
                    function onChanged() { chart.requestPaint() }
                }
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    const v = values
                    if (v.length < 2)
                        return
                    let lo = 100, hi = 100
                    for (let i = 0; i < v.length; ++i) {
                        lo = Math.min(lo, v[i])
                        hi = Math.max(hi, v[i])
                    }
                    const span = Math.max(hi - lo, 10)
                    lo -= span * 0.1
                    hi += span * 0.1
                    const y = value => height - (value - lo) / (hi - lo) * height
                    const x = i => i / (v.length - 1) * width

                    ctx.strokeStyle = theme.muted
                    ctx.globalAlpha = 0.5
                    ctx.setLineDash([3, 3])
                    ctx.beginPath()
                    ctx.moveTo(0, y(100))
                    ctx.lineTo(width, y(100))
                    ctx.stroke()
                    ctx.setLineDash([])
                    ctx.globalAlpha = 1

                    ctx.strokeStyle = theme.accent
                    ctx.lineWidth = 1.5
                    ctx.lineJoin = "round"
                    ctx.beginPath()
                    for (let i = 0; i < v.length; ++i) {
                        if (i === 0) ctx.moveTo(x(i), y(v[i]))
                        else ctx.lineTo(x(i), y(v[i]))
                    }
                    ctx.stroke()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 1
                color: theme.muted
                opacity: 0.25
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Figure { caption: qsTr("Loot (TT)"); value: F.ped(s.loot) }
                Figure { caption: qsTr("Cost / h"); value: s.costPerHour > 0 ? F.ped(s.costPerHour, 0) : "–" }
                Figure { caption: qsTr("Kills"); value: s.kills }
            }

            // The latest drop, so a global or a good stack is noticed.
            RowLayout {
                Layout.fillWidth: true
                visible: win.lastLoot !== null
                spacing: 8
                Rectangle {
                    width: 3
                    Layout.fillHeight: true
                    radius: 1
                    color: theme.accent
                }
                Label {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: win.lastLoot ? win.lastLoot.item : ""
                    color: theme.foreground
                    font.pixelSize: 12
                }
                Label {
                    text: win.lastLoot ? F.ped(win.lastLoot.value) : ""
                    color: theme.muted
                    font.pixelSize: 12
                    font.family: "monospace"
                }
            }

            // The week against the stop-loss, as a bar that fills with losses.
            ColumnLayout {
                Layout.fillWidth: true
                visible: s.stopLoss > 0
                spacing: 4
                RowLayout {
                    Layout.fillWidth: true
                    Caption {
                        Layout.fillWidth: true
                        text: s.overStopLoss ? qsTr("Stop-loss reached") : qsTr("This week")
                        color: s.overStopLoss ? theme.negative : theme.muted
                    }
                    Small {
                        text: qsTr("%1 of -%2").arg(F.signed(s.weekNet, 0)).arg(F.ped(s.stopLoss, 0))
                        color: s.overStopLoss ? theme.negative : s.weekNet >= 0 ? theme.positive : theme.muted
                    }
                }
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 4
                    radius: 2
                    color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.25)
                    Rectangle {
                        width: parent.width * win.weekUsed
                        height: parent.height
                        radius: 2
                        color: win.weekUsed >= 0.75 ? theme.negative : theme.accent
                    }
                }
            }
        }
    }
}
