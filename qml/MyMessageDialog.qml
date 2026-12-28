import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences

// Message ou demande de confirmation, au style de l'interface principale
MyDialog {
    id: control
    property string text: ""
    property string informativeText: ""

    width: Math.min(460, Overlay.overlay ? Overlay.overlay.width - 40 : 460)

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        Text {
            Layout.fillWidth: true
            visible: control.text !== ""
            text: control.text
            wrapMode: Text.WordWrap
            color: Theme.accent
            font.pixelSize: 15
            font.bold: true
        }

        Text {
            Layout.fillWidth: true
            visible: control.informativeText !== ""
            text: control.informativeText
            wrapMode: Text.WordWrap
            color: Theme.textMuted
            font.pixelSize: 14
        }
    }
}
