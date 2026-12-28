import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences

// Histogramme horizontal : une barre par élément, libellé à gauche, valeur à droite
// bars : [{label, value, color, detail, bold}] ; detail est affiché au survol
ColumnLayout {
    id: control
    property var bars: []
    // Valeur de la barre pleine (0 : la plus grande valeur)
    property real maxValue: 0
    property string suffix: " %"
    property int decimals: 1
    property int labelWidth: 150
    property string emptyText: "Aucune donnée"

    readonly property real scaleMax: maxValue > 0 ? maxValue
                                                  : Math.max(1, ...bars.map(b => b.value))
    spacing: 6

    Text {
        visible: control.bars.length === 0
        text: control.emptyText
        color: Theme.textMuted
        font.pixelSize: 14
    }

    Repeater {
        model: control.bars
        RowLayout {
            id: barRow
            required property var modelData
            Layout.fillWidth: true
            spacing: 8

            Text {
                Layout.preferredWidth: control.labelWidth
                text: modelData.label
                elide: Text.ElideRight
                font.pixelSize: 13
                font.bold: modelData.bold === true
                color: Theme.text
            }

            // Piste et barre
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 18
                radius: 3
                color: Theme.track
                Rectangle {
                    height: parent.height
                    radius: 3
                    width: parent.width * Math.min(1, barRow.modelData.value / control.scaleMax)
                    color: barRow.modelData.color || Theme.accentFill
                    Behavior on width {
                        NumberAnimation {
                            duration: 200
                        }
                    }
                }
                HoverHandler {
                    id: barHover
                }
                ToolTip.visible: barHover.hovered && (barRow.modelData.detail || "") !== ""
                ToolTip.text: barRow.modelData.detail || ""
            }

            Text {
                Layout.preferredWidth: 56
                horizontalAlignment: Text.AlignRight
                text: modelData.value.toFixed(control.decimals) + control.suffix
                font.pixelSize: 13
                color: Theme.textMuted
            }
        }
    }
}
