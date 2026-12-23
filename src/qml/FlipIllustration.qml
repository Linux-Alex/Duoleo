import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami

Canvas {
    id: canvas

    property color inkColor: Kirigami.Theme.textColor
    property color paperColor: Kirigami.Theme.backgroundColor
    property color accentColor: Kirigami.Theme.highlightColor

    renderTarget: Canvas.FramebufferObject
    renderStrategy: Canvas.Cooperative

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const scale = Math.min(width / 430, height / 170)
        ctx.save()
        ctx.translate((width - 430 * scale) / 2, (height - 170 * scale) / 2)
        ctx.scale(scale, scale)

        const stack = function(x, lines) {
            for (let layer = 2; layer >= 0; --layer) {
                ctx.beginPath()
                ctx.rect(x + layer * 5, 39 + layer * 6, 90, 67)
                ctx.fillStyle = paperColor
                ctx.fill()
                ctx.lineWidth = 1.6
                ctx.strokeStyle = inkColor
                ctx.stroke()
            }
            ctx.lineWidth = 3
            ctx.strokeStyle = accentColor
            const mark = x === 46 ? 54 : 86
            ctx.beginPath()
            ctx.moveTo(x + 13, mark)
            ctx.lineTo(x + 53, mark)
            ctx.moveTo(x + 13, mark + 7)
            ctx.lineTo(x + 40, mark + 7)
            ctx.stroke()
            ctx.fillStyle = inkColor
            ctx.font = "15px Sans"
            ctx.textAlign = "center"
            ctx.fillText(lines, x + 45, 132)
        }

        stack(46, qsTr("Fronts scanned"))
        stack(291, qsTr("Reload flipped stack"))

        ctx.beginPath()
        ctx.moveTo(161, 88)
        ctx.bezierCurveTo(180, 39, 239, 31, 267, 80)
        ctx.lineWidth = 3
        ctx.lineCap = "round"
        ctx.strokeStyle = accentColor
        ctx.stroke()
        ctx.beginPath()
        ctx.moveTo(267, 80)
        ctx.lineTo(251, 72)
        ctx.moveTo(267, 80)
        ctx.lineTo(269, 62)
        ctx.stroke()
        ctx.restore()
    }

    onInkColorChanged: requestPaint()
    onPaperColorChanged: requestPaint()
    onAccentColorChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    Component.onCompleted: requestPaint()
}
