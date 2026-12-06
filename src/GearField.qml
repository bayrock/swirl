import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Format.js" as F

// Finds a weapon, amp or heal by name in the Entropia Nexus list and puts
// it in the loadout. Arrow keys move through the matches, Enter picks one.
ColumnLayout {
    id: field
    property string slot
    property string label
    property string current
    spacing: 0

    function pick(name) {
        backend.setGear(slot, name)
        input.text = name
        matches.close()
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 6

        TextField {
            id: input
            Layout.fillWidth: true
            placeholderText: field.label
            text: field.current
            enabled: backend.gearCount > 0
            selectByMouse: true
            onTextEdited: {
                results.model = text.trim().length >= 2 ? backend.searchGear(text, field.slot) : []
                results.currentIndex = 0
                if (results.count > 0)
                    matches.open()
                else
                    matches.close()
            }
            Keys.onDownPressed: results.incrementCurrentIndex()
            Keys.onUpPressed: results.decrementCurrentIndex()
            Keys.onReturnPressed: if (matches.opened && results.count > 0) field.pick(results.model[results.currentIndex].name)
            Keys.onEscapePressed: {
                matches.close()
                text = field.current
            }
            onActiveFocusChanged: if (!activeFocus && !matches.opened) text = field.current
        }
        // Kept in the layout when empty so every field is the same width.
        ToolButton {
            opacity: field.current.length > 0 ? 1 : 0
            enabled: field.current.length > 0
            text: "×"
            font.pixelSize: 16
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Remove from the loadout")
            onClicked: {
                backend.setGear(field.slot, "")
                input.text = ""
            }
        }
    }

    Popup {
        id: matches
        y: input.height
        width: input.width
        padding: 4
        height: Math.min(results.contentHeight + 8, 260)
        Material.roundedScale: theme.radius
        // Typing continues in the field while the list is open.
        focus: false
        closePolicy: Popup.CloseOnPressOutsideParent | Popup.CloseOnEscape

        ListView {
            id: results
            anchors.fill: parent
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            highlightMoveDuration: 0
            delegate: ItemDelegate {
                required property var modelData
                required property int index
                width: ListView.view.width
                highlighted: ListView.isCurrentItem
                onClicked: field.pick(modelData.name)
                contentItem: RowLayout {
                    spacing: 10
                    Label {
                        Layout.fillWidth: true
                        text: modelData.name
                        elide: Text.ElideRight
                        color: theme.foreground
                    }
                    Label {
                        visible: modelData.efficiency > 0
                        text: F.percent(modelData.efficiency)
                        color: theme.muted
                        font.pixelSize: 12
                    }
                    Label {
                        text: qsTr("%1 PEC").arg(F.ped(modelData.cost, 3))
                        color: theme.muted
                        font.family: "monospace"
                        font.pixelSize: 12
                    }
                }
            }
        }
    }
}
