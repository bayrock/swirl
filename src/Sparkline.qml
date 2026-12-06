import QtQuick

// A row of thin bars, one per value: enough to see a trend at a glance.
Canvas {
    id: spark
    property var values: []
    property color color: theme.accent

    implicitWidth: 150
    implicitHeight: 22
    onValuesChanged: requestPaint()
    onColorChanged: requestPaint()
    onWidthChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const n = values.length
        if (n === 0)
            return
        let max = 0
        for (let i = 0; i < n; ++i)
            max = Math.max(max, values[i])
        const step = width / n
        const bar = Math.max(1, step - 1)
        ctx.fillStyle = color
        for (let i = 0; i < n; ++i) {
            if (values[i] <= 0) {
                ctx.globalAlpha = 0.18
                ctx.fillRect(i * step, height - 1, bar, 1)
                continue
            }
            ctx.globalAlpha = 0.9
            const h = Math.max(2, (height - 2) * values[i] / max)
            ctx.fillRect(i * step, height - h, bar, h)
        }
    }
}
