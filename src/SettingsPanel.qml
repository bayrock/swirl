import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// What turns shots into PED, and which log to follow.
Dialog {
    id: dialog
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(560, parent.width - 40)
    modal: true
    title: qsTr("Settings")
    standardButtons: Dialog.Close
    Material.roundedScale: theme.radius

    onOpened: {
        avatar.text = backend.avatar
        shot.text = backend.costPerShot > 0 ? backend.costPerShot : ""
        heal.text = backend.costPerHeal > 0 ? backend.costPerHeal : ""
        log.text = backend.logPath
        avatar.forceActiveFocus()
    }
    onClosed: {
        backend.avatar = avatar.text.trim()
        backend.costPerShot = Number(shot.text.replace(",", ".")) || 0
        backend.costPerHeal = Number(heal.text.replace(",", ".")) || 0
        if (log.text.trim() !== backend.logPath)
            backend.logPath = log.text.trim()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        TextField {
            id: avatar
            Layout.fillWidth: true
            placeholderText: qsTr("Avatar name (to spot your own globals)")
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
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: theme.muted
            font.pixelSize: 12
            text: qsTr("Cost per shot = weapon decay + amp and scope decay + ammo burn ÷ 100, all in PEC. The item info window shows decay and ammo burn.")
        }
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
        Label {
            visible: backend.logCandidates.length === 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: theme.muted
            font.pixelSize: 12
            text: qsTr("No chat.log found in Steam (Proton), Wine or Lutris prefixes. In the game, turn on Options > HUD > Main Chat Logging, then press R in the main window.")
        }
    }
}
