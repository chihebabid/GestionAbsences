import QtQuick
import QtQuick.Controls
import com.enhancetech.absences

// Courbe : une valeur par point, dans l'ordre
// points : [{label, value, color, detail}] ; thresholds : [{value, color}] (lignes pointillées)
// Le survol d'un point affiche son libellé, sa valeur et son détail
Item {
    id: control
    property var points: []
    property var thresholds: []
    property string suffix: " %"
    // Valeur du haut de l'axe (0 : selon les points, au moins minMax)
    property real maxValue: 0
    property real minMax: 10
    property string emptyText: "Aucune donnée"

    readonly property real scaleMax: {
        if (maxValue > 0)
            return maxValue
        // Multiple de 20 : graduations rondes (quarts multiples de 5)
        let top = Math.max(minMax, ...points.map(p => p.value), ...thresholds.map(t => t.value + 5))
        return Math.ceil(top / 20) * 20
    }
    // Zone de tracé
    readonly property real plotLeft: 44
    readonly property real plotRightMargin: 12
    readonly property real plotTop: 10
    readonly property real plotBottomMargin: 28
    property int hoveredIndex: -1

    implicitHeight: 240
    onPointsChanged: canvas.requestPaint()
    onScaleMaxChanged: canvas.requestPaint()
    onWidthChanged: canvas.requestPaint()
    onHeightChanged: canvas.requestPaint()
    onHoveredIndexChanged: canvas.requestPaint()
    Connections {
        target: Theme
        function onDarkChanged() { canvas.requestPaint() }
    }

    function xOf(i) {
        let w = width - plotLeft - plotRightMargin
        return points.length <= 1 ? plotLeft + w / 2 : plotLeft + w * i / (points.length - 1)
    }
    function yOf(v) {
        return plotTop + (height - plotTop - plotBottomMargin) * (1 - v / scaleMax)
    }

    Text {
        anchors.centerIn: parent
        visible: control.points.length === 0
        text: control.emptyText
        color: Theme.textMuted
        font.pixelSize: 14
    }

    Canvas {
        id: canvas
        anchors.fill: parent
        visible: control.points.length > 0
        onPaint: {
            let ctx = getContext("2d")
            ctx.reset()
            let c = control
            let plotRight = width - c.plotRightMargin
            let plotBottom = height - c.plotBottomMargin
            ctx.font = "11px sans-serif"

            // Grille horizontale et graduations
            ctx.textAlign = "right"
            ctx.textBaseline = "middle"
            for (let k = 0; k <= 4; ++k) {
                let v = c.scaleMax * k / 4
                let y = c.yOf(v)
                ctx.strokeStyle = k === 0 ? Theme.textFaint : Theme.gridLine
                ctx.lineWidth = 1
                ctx.beginPath()
                ctx.moveTo(c.plotLeft, y)
                ctx.lineTo(plotRight, y)
                ctx.stroke()
                ctx.fillStyle = Theme.textFaint
                ctx.fillText(Math.round(v) + c.suffix, c.plotLeft - 6, y)
            }

            // Seuils
            for (let t of c.thresholds) {
                let y = c.yOf(t.value)
                ctx.strokeStyle = t.color
                ctx.setLineDash([5, 4])
                ctx.beginPath()
                ctx.moveTo(c.plotLeft, y)
                ctx.lineTo(plotRight, y)
                ctx.stroke()
                ctx.setLineDash([])
            }

            // Libellés de l'axe horizontal (une dizaine au plus)
            ctx.textAlign = "center"
            ctx.textBaseline = "top"
            ctx.fillStyle = Theme.textFaint
            let step = Math.max(1, Math.ceil(c.points.length / 10))
            for (let i = 0; i < c.points.length; i += step) {
                // Premier et dernier libellés alignés sur les bords de la zone de tracé
                ctx.textAlign = c.points.length > 1 && i === 0 ? "left"
                              : (c.points.length > 1 && i === c.points.length - 1 ? "right" : "center")
                ctx.fillText(c.points[i].label, c.xOf(i), plotBottom + 6)
            }

            // Courbe
            ctx.strokeStyle = Theme.accent
            ctx.lineWidth = 2
            ctx.beginPath()
            for (let i = 0; i < c.points.length; ++i) {
                let x = c.xOf(i)
                let y = c.yOf(c.points[i].value)
                if (i === 0)
                    ctx.moveTo(x, y)
                else
                    ctx.lineTo(x, y)
            }
            ctx.stroke()

            // Points
            for (let i = 0; i < c.points.length; ++i) {
                ctx.beginPath()
                ctx.arc(c.xOf(i), c.yOf(c.points[i].value), i === c.hoveredIndex ? 6 : 4, 0, 2 * Math.PI)
                ctx.fillStyle = c.points[i].color || Theme.accent
                ctx.fill()
                ctx.strokeStyle = Theme.surface
                ctx.lineWidth = 1.5
                ctx.stroke()
            }
        }
    }

    // Point le plus proche du pointeur
    MouseArea {
        id: hoverArea
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.NoButton
        onPositionChanged: mouse => {
            if (control.points.length === 0) {
                control.hoveredIndex = -1
                return
            }
            let best = 0
            for (let i = 1; i < control.points.length; ++i)
                if (Math.abs(control.xOf(i) - mouse.x) < Math.abs(control.xOf(best) - mouse.x))
                    best = i
            control.hoveredIndex = Math.abs(control.xOf(best) - mouse.x) < 24 ? best : -1
        }
        onExited: control.hoveredIndex = -1
    }

    ToolTip {
        visible: control.hoveredIndex >= 0
        x: control.hoveredIndex >= 0 ? Math.min(control.xOf(control.hoveredIndex) + 8, control.width - width) : 0
        y: control.hoveredIndex >= 0 ? Math.max(0, control.yOf(control.points[control.hoveredIndex].value) - height - 8) : 0
        text: {
            if (control.hoveredIndex < 0)
                return ""
            let p = control.points[control.hoveredIndex]
            return p.label + " : " + p.value.toFixed(1) + control.suffix + (p.detail ? "\n" + p.detail : "")
        }
    }
}
