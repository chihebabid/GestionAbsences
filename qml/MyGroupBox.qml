import QtQuick
import QtQuick.Controls
import com.enhancetech.absences

GroupBox {
    anchors.margins: 5
    label: Label {
        text: parent.title
        color: Theme.accent
        font.pixelSize: 14
        font.bold: true
        padding: 10
    }
    background: Rectangle {
        border.color: Theme.accent // ← Couleur de la bordure
        border.width: 2
        radius: 5
        color: "transparent"
    }
}
