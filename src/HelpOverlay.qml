import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Every shortcut, shown with ?.
Rectangle {
    id: overlay
    signal dismissed()
    color: "#cc000000"

    MouseArea {
        anchors.fill: parent
        onClicked: overlay.dismissed()
    }

    Rectangle {
        anchors.centerIn: parent
        width: grid.implicitWidth + 48
        height: grid.implicitHeight + 48
        radius: theme.radius
        color: theme.surface

        GridLayout {
            id: grid
            anchors.centerIn: parent
            columns: 2
            columnSpacing: 24
            rowSpacing: 8

            Repeater {
                model: [
                    ["Space", qsTr("Start or stop a session")],
                    ["S", qsTr("Settings: costs, avatar, log")],
                    ["R", qsTr("Look for chat.log again")],
                    ["?", qsTr("Show or hide this help")],
                    ["Esc", qsTr("Close")],
                    ["Q", qsTr("Quit")]
                ]
                delegate: RowLayout {
                    required property var modelData
                    Layout.columnSpan: 2
                    spacing: 24
                    Label {
                        Layout.preferredWidth: 60
                        text: modelData[0]
                        color: theme.accent
                        font.family: "monospace"
                        font.bold: true
                    }
                    Label {
                        text: modelData[1]
                        color: theme.foreground
                    }
                }
            }
        }
    }
}
