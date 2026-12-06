import QtQuick
import QtQuick.Controls

// Return % after each kill, with the 100% break-even line. Hunts swing hard
// early on, so the vertical range follows the data but always shows 100%.
Rectangle {
    id: chart
    property var values: []

    radius: theme.radius
    color: theme.surface

    onValuesChanged: canvas.requestPaint()
    Connections {
        target: theme
        function onChanged() { canvas.requestPaint() }
    }

    Label {
        anchors.centerIn: parent
        visible: chart.values.length < 2
        text: qsTr("Return per kill appears here once you have a cost per shot and a few kills")
        color: theme.muted
        font.pixelSize: 12
    }

    Label {
        x: 10; y: 6
        visible: chart.values.length >= 2
        text: qsTr("Return per kill")
        color: theme.muted
        font.pixelSize: 11
    }

    Canvas {
        id: canvas
        anchors.fill: parent
        anchors.margins: 10
        anchors.topMargin: 22
        visible: chart.values.length >= 2

        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const v = chart.values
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

            // Break-even.
            ctx.strokeStyle = theme.muted
            ctx.globalAlpha = 0.5
            ctx.setLineDash([4, 4])
            ctx.beginPath()
            ctx.moveTo(0, y(100))
            ctx.lineTo(width, y(100))
            ctx.stroke()
            ctx.setLineDash([])
            ctx.globalAlpha = 1

            ctx.strokeStyle = theme.accent
            ctx.lineWidth = 2
            ctx.lineJoin = "round"
            ctx.beginPath()
            for (let i = 0; i < v.length; ++i) {
                if (i === 0) ctx.moveTo(x(i), y(v[i]))
                else ctx.lineTo(x(i), y(v[i]))
            }
            ctx.stroke()
        }
    }
}
