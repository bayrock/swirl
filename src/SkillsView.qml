import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as F

// Skill and attribute gains across every saved session, day by day for the
// last 30 days: which skills a hunt is actually feeding.
Rectangle {
    id: view
    radius: theme.radius
    color: theme.surface

    // Gains from a running session are saved as they arrive; reading them
    // again when the view is shown keeps it current without a timer.
    onVisibleChanged: if (visible) backend.refreshHistory()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Label {
                Layout.preferredWidth: 220
                text: qsTr("Skill")
                color: theme.muted
                font.pixelSize: 11
            }
            Label {
                Layout.preferredWidth: 90
                horizontalAlignment: Text.AlignRight
                text: qsTr("This week")
                color: theme.muted
                font.pixelSize: 11
            }
            Label {
                Layout.preferredWidth: 90
                horizontalAlignment: Text.AlignRight
                text: qsTr("30 days")
                color: theme.muted
                font.pixelSize: 11
            }
            Label {
                Layout.fillWidth: true
                leftPadding: 10
                text: qsTr("Per day, oldest on the left")
                color: theme.muted
                font.pixelSize: 11
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 2
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            model: backend.skillTrends
            delegate: RowLayout {
                required property var modelData
                width: ListView.view.width
                height: 28
                spacing: 10
                Label {
                    Layout.preferredWidth: 220
                    text: modelData.name
                    elide: Text.ElideRight
                    color: modelData.attribute ? theme.accent : theme.foreground
                    font.pixelSize: 13
                }
                Label {
                    Layout.preferredWidth: 90
                    horizontalAlignment: Text.AlignRight
                    text: Number(modelData.week).toLocaleString(Qt.locale(), 'f', 4)
                    color: modelData.week > 0 ? theme.foreground : theme.muted
                    font.family: "monospace"
                    font.pixelSize: 13
                }
                Label {
                    Layout.preferredWidth: 90
                    horizontalAlignment: Text.AlignRight
                    text: Number(modelData.total).toLocaleString(Qt.locale(), 'f', 4)
                    color: theme.muted
                    font.family: "monospace"
                    font.pixelSize: 13
                }
                Sparkline {
                    Layout.fillWidth: true
                    Layout.leftMargin: 10
                    Layout.preferredHeight: 20
                    values: modelData.days
                    color: modelData.attribute ? theme.accent : theme.positive
                }
            }

            Label {
                anchors.centerIn: parent
                visible: list.count === 0
                width: parent.width - 40
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: qsTr("No skill gains saved in the last 30 days. They are recorded while a session runs.")
                color: theme.muted
            }
        }
    }
}
