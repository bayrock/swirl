import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// What turns shots into PED, the weekly limit, the overlay and which log to
// follow.
Dialog {
    id: dialog
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(620, parent.width - 40)
    height: Math.min(implicitHeight, parent.height - 40)
    modal: true
    title: qsTr("Settings")
    standardButtons: Dialog.Close
    Material.roundedScale: theme.radius
    // The title and button rows take their color from this, so the whole
    // dialog is one surface.
    Material.background: theme.surface
    background: Rectangle {
        color: theme.surface
        radius: theme.radius
        border.width: 1
        border.color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.25)
    }

    component Heading: Label {
        Layout.topMargin: 6
        font.pixelSize: 13
        font.bold: true
        color: theme.accent
    }
    component Note: Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: theme.muted
        font.pixelSize: 12
    }

    function number(text) { return Number(String(text).replace(",", ".")) || 0 }
    // What the cost fields were last filled with. A cost is only written
    // back when the player changed it, so the rounding in the field never
    // replaces the exact cost of the picked gear.
    property string shownShot
    property string shownHeal
    function showCosts() {
        shownShot = backend.costPerShot > 0 ? String(Number(backend.costPerShot.toFixed(4))) : ""
        shownHeal = backend.costPerHeal > 0 ? String(Number(backend.costPerHeal.toFixed(4))) : ""
        if (!shot.activeFocus)
            shot.text = shownShot
        if (!heal.activeFocus)
            heal.text = shownHeal
    }

    onOpened: {
        avatar.text = backend.avatar
        showCosts()
        stopLoss.text = backend.stopLoss > 0 ? backend.stopLoss : ""
        log.text = backend.logPath
        avatar.forceActiveFocus()
    }
    onClosed: {
        backend.avatar = avatar.text.trim()
        if (shot.text !== shownShot)
            backend.costPerShot = number(shot.text)
        if (heal.text !== shownHeal)
            backend.costPerHeal = number(heal.text)
        backend.stopLoss = number(stopLoss.text)
        if (log.text.trim() !== backend.logPath)
            backend.logPath = log.text.trim()
    }
    // Picking gear recomputes the costs; show the new numbers at once.
    Connections {
        target: backend
        function onSettingsChanged() {
            if (dialog.opened)
                dialog.showCosts()
        }
    }

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            width: parent.width
            spacing: 10

            TextField {
                id: avatar
                Layout.fillWidth: true
                // Room for the floating label inside the scrolling area.
                Layout.topMargin: 10
                placeholderText: qsTr("Avatar name (to spot your own globals)")
            }

            Heading { text: qsTr("Loadout") }
            GearField {
                Layout.fillWidth: true
                slot: "weapon"
                label: qsTr("Weapon")
                current: backend.weapon
            }
            GearField {
                Layout.fillWidth: true
                slot: "amp"
                label: qsTr("Amplifier")
                current: backend.amp
            }
            GearField {
                Layout.fillWidth: true
                slot: "heal"
                label: qsTr("Healing tool or chip")
                current: backend.healTool
            }
            Note {
                visible: backend.loadoutText.length > 0
                text: backend.loadoutText
                color: theme.foreground
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Note { text: backend.gearMessage }
                Button {
                    text: backend.gearCount > 0 ? qsTr("Update list") : qsTr("Download list")
                    enabled: !backend.gearBusy
                    flat: backend.gearCount > 0
                    highlighted: backend.gearCount === 0
                    onClicked: backend.updateGear()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                TextField {
                    id: shot
                    Layout.fillWidth: true
                    placeholderText: qsTr("Cost per shot (PEC)")
                    inputMethodHints: Qt.ImhFormattedNumbersOnly
                }
                TextField {
                    id: heal
                    Layout.fillWidth: true
                    placeholderText: qsTr("Cost per heal (PEC)")
                    inputMethodHints: Qt.ImhFormattedNumbersOnly
                }
            }
            Note {
                text: qsTr("Picking gear fills these in: decay + ammo burn ÷ 100 for the weapon and amp. Add scopes, sights and enhancers by hand; any number you type is kept until you pick a different weapon.")
            }

            Heading { text: qsTr("Weekly stop-loss") }
            TextField {
                id: stopLoss
                Layout.fillWidth: true
                placeholderText: qsTr("Stop hunting for the week at this net loss (PED)")
                inputMethodHints: Qt.ImhFormattedNumbersOnly
            }
            Note { text: qsTr("Counted with markup from Monday. The header turns red when the week reaches it. Leave empty to turn it off.") }

            Heading { text: qsTr("Overlay") }
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Switch {
                    text: qsTr("Show over the game (O)")
                    checked: hud.visible
                    onToggled: hud.visible = checked
                }
                Item { Layout.fillWidth: true }
                ComboBox {
                    Layout.preferredWidth: 180
                    model: [
                        { value: "top-left", text: qsTr("Top left") },
                        { value: "top-right", text: qsTr("Top right") },
                        { value: "bottom-left", text: qsTr("Bottom left") },
                        { value: "bottom-right", text: qsTr("Bottom right") }
                    ]
                    textRole: "text"
                    valueRole: "value"
                    Component.onCompleted: currentIndex = indexOfValue(hud.corner)
                    onActivated: hud.corner = currentValue
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Label {
                    text: qsTr("From the side")
                    color: theme.muted
                    font.pixelSize: 12
                }
                SpinBox {
                    from: 0; to: 4000; stepSize: 10
                    editable: true
                    value: hud.offsetX
                    onValueModified: hud.offsetX = value
                }
                Item { Layout.fillWidth: true }
                Label {
                    text: hud.corner.startsWith("top") ? qsTr("From the top") : qsTr("From the bottom")
                    color: theme.muted
                    font.pixelSize: 12
                }
                SpinBox {
                    from: 0; to: 4000; stepSize: 10
                    editable: true
                    value: hud.offsetY
                    onValueModified: hud.offsetY = value
                }
            }
            Note {
                text: qsTr("In pixels, to clear the game's own HUD. The overlay steps aside while Swirl's window is in front, and shows for a moment when you move it.")
            }
            Note {
                visible: !hud.layerShell
                text: qsTr("Without Wayland layer-shell the overlay is an ordinary window; your compositor may put a fullscreen game above it.")
            }

            Heading { text: qsTr("Chat log") }
            TextField {
                id: log
                Layout.fillWidth: true
                placeholderText: qsTr("chat.log path")
            }
            Repeater {
                model: backend.logCandidates
                delegate: ItemDelegate {
                    required property string modelData
                    Layout.fillWidth: true
                    text: modelData
                    font.pixelSize: 12
                    highlighted: modelData === log.text
                    onClicked: log.text = modelData
                }
            }
            Note {
                visible: backend.logCandidates.length === 0
                text: qsTr("No chat.log found in Steam (Proton), Wine or Lutris prefixes. In the game, turn on Options > HUD > Main Chat Logging, then press R in the main window.")
            }
        }
    }
}
