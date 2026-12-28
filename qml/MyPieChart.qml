import QtQuick
import QtQuick.Layouts
import com.enhancetech.absences

// Camembert avec légende (nombre et pourcentage de chaque part)
// slices : [{label, value, color}] ; les parts nulles sont ignorées
RowLayout {
    id: control
    property var slices: []
    // Titre de la légende ; emptyText si toutes les parts sont nulles
    property string title: ""
    property string emptyText: "Aucune donnée"
    property int diameter: 170

    readonly property var visibleSlices: slices.filter(s => s.value > 0)
    readonly property real total: visibleSlices.reduce((sum, s) => sum + s.value, 0)

    spacing: 24
    onVisibleSlicesChanged: pie.requestPaint()
    Connections {
        target: Theme
        function onDarkChanged() { pie.requestPaint() }
    }

    Canvas {
        id: pie
        Layout.preferredWidth: control.diameter
        Layout.preferredHeight: control.diameter
        Layout.alignment: Qt.AlignVCenter
        onPaint: {
            let ctx = getContext("2d")
            ctx.reset()
            let cx = width / 2
            let cy = height / 2
            let r = Math.min(width, height) / 2 - 4
            if (control.total === 0) {
                ctx.beginPath()
                ctx.arc(cx, cy, r, 0, 2 * Math.PI)
                ctx.fillStyle = Theme.track
                ctx.fill()
                return
            }
            // Parts dans le sens horaire, à partir de midi
            let angle = -Math.PI / 2
            for (let s of control.visibleSlices) {
                let sweep = 2 * Math.PI * s.value / control.total
                ctx.beginPath()
                ctx.moveTo(cx, cy)
                ctx.arc(cx, cy, r, angle, angle + sweep)
                ctx.closePath()
                ctx.fillStyle = s.color
                ctx.fill()
                // Séparation entre les parts
                if (control.visibleSlices.length > 1) {
                    ctx.strokeStyle = Theme.surface
                    ctx.lineWidth = 2
                    ctx.stroke()
                }
                angle += sweep
            }
        }
    }

    // Légende
    ColumnLayout {
        Layout.alignment: Qt.AlignVCenter
        spacing: 6

        Text {
            text: control.total > 0 ? control.title : control.emptyText
            font.pixelSize: 14
            font.bold: true
            color: Theme.accent
        }

        Repeater {
            model: control.visibleSlices
            RowLayout {
                required property var modelData
                spacing: 8
                Rectangle {
                    width: 14
                    height: 14
                    radius: 3
                    color: modelData.color
                }
                Text {
                    color: Theme.text
                    Layout.preferredWidth: 90
                    text: modelData.label
                    font.pixelSize: 14
                }
                Text {
                    text: modelData.value + "  (" + (100 * modelData.value / control.total).toFixed(1) + " %)"
                    font.pixelSize: 14
                    color: Theme.textMuted
                }
            }
        }
    }

    Item {
        Layout.fillWidth: true
    }
}
