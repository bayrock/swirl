import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Format.js" as F

// What loot sells for above TT. Items from the current session come first,
// so the ones that matter today are the ones to fill in.
RowLayout {
    id: view
    spacing: 14

    Rectangle {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 3
        radius: theme.radius
        color: theme.surface

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 6

            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Label { Layout.fillWidth: true; text: qsTr("Item"); color: theme.muted; font.pixelSize: 11 }
                Label { Layout.preferredWidth: 110; text: qsTr("Markup"); color: theme.muted; font.pixelSize: 11 }
                Label { Layout.preferredWidth: 80; horizontalAlignment: Text.AlignRight; text: qsTr("TT"); color: theme.muted; font.pixelSize: 11 }
                Label { Layout.preferredWidth: 90; horizontalAlignment: Text.AlignRight; text: qsTr("With markup"); color: theme.muted; font.pixelSize: 11 }
            }

            ListView {
                id: list
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 2
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                model: backend.markupList
                delegate: RowLayout {
                    required property var modelData
                    width: ListView.view.width
                    height: 40
                    spacing: 10
                    Label {
                        Layout.fillWidth: true
                        text: modelData.item
                        elide: Text.ElideRight
                        color: modelData.looted ? theme.foreground : theme.muted
                        font.pixelSize: 13
                    }
                    InlineField {
                        Layout.preferredWidth: 110
                        text: modelData.markup
                        placeholder: modelData.looted ? qsTr("not set") : ""
                        // Saved when leaving the field; an entry Swirl can't read
                        // turns red and keeps what was there before.
                        onEdited: {
                            if (text === modelData.markup)
                                return
                            bad = !backend.setMarkup(modelData.item, text)
                        }
                        ToolTip.visible: bad
                        ToolTip.text: qsTr("Write a percent of TT (104.5) or PED above TT (+12.50)")
                    }
                    Label {
                        Layout.preferredWidth: 80
                        horizontalAlignment: Text.AlignRight
                        text: modelData.looted ? F.ped(modelData.tt) : ""
                        color: theme.muted
                        font.family: "monospace"
                        font.pixelSize: 13
                    }
                    Label {
                        Layout.preferredWidth: 90
                        horizontalAlignment: Text.AlignRight
                        text: modelData.looted ? F.ped(modelData.withMarkup) : ""
                        color: modelData.withMarkup > modelData.tt ? theme.positive : theme.muted
                        font.family: "monospace"
                        font.pixelSize: 13
                    }
                }

                Label {
                    anchors.centerIn: parent
                    visible: list.count === 0
                    width: parent.width - 40
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: qsTr("Loot from the current session appears here to price. You can also paste a list on the right.")
                    color: theme.muted
                }
            }
        }
    }

    Rectangle {
        Layout.fillHeight: true
        Layout.preferredWidth: 320
        Layout.maximumWidth: 360
        radius: theme.radius
        color: theme.surface

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 10

            Label {
                text: qsTr("Paste markup")
                font.pixelSize: 14
                font.bold: true
                color: theme.foreground
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: theme.muted
                font.pixelSize: 12
                text: qsTr("One item per line: its name, then a percent of TT (Animal Oil Residue 104.5%) or the PED above TT for single items (Looted Gun (L) +12.50). Copy from the auction or a spreadsheet.")
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                TextArea {
                    id: paste
                    objectName: "markupPaste"
                    wrapMode: TextEdit.NoWrap
                    font.family: "monospace"
                    font.pixelSize: 12

                    // An example in place of placeholderText: Material floats a
                    // placeholder up as a label, which collides with typed text
                    // when it runs over several lines. This one simply goes away
                    // once the box has the cursor.
                    Label {
                        x: paste.leftPadding
                        y: paste.topPadding
                        visible: paste.text.length === 0 && !paste.activeFocus
                        text: "Animal Oil Residue 104.5%\nShrapnel 101\nLooted Gun (L) +12.50"
                        color: theme.muted
                        font: paste.font
                    }
                }
            }
            Button {
                Layout.fillWidth: true
                text: qsTr("Import")
                highlighted: true
                enabled: paste.text.trim().length > 0
                onClicked: {
                    result.text = backend.importMarkup(paste.text)
                    paste.text = ""
                }
            }
            Label {
                id: result
                Layout.fillWidth: true
                visible: text.length > 0
                wrapMode: Text.WordWrap
                color: theme.muted
                font.pixelSize: 12
            }
        }
    }
}
