import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences

// Boîte de dialogue au style de l'interface principale :
// fond uni, bordure bleue, en-tête dégradé comme la barre d'outils, boutons MyButton
Dialog {
    id: control
    property string acceptText: "OK"
    property string rejectText: "Annuler"
    // Faux : un seul bouton (information)
    property bool cancelable: true
    // Faux : validation impossible (ex. saisie incorrecte)
    property bool acceptEnabled: true

    modal: true
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.CloseOnEscape
    padding: 16
    font.pixelSize: 14

    // Voile sombre derrière la boîte, aussi en mode sombre
    Overlay.modal: Rectangle { color: Theme.dim }

    background: Rectangle {
        color: Theme.surface
        radius: 5
        border.color: Theme.accent
        border.width: 2
    }

    header: Item {
        implicitHeight: 44
        Rectangle {
            anchors.fill: parent
            anchors.margins: 2
            topLeftRadius: 4
            topRightRadius: 4
            gradient: Gradient {
                GradientStop {
                    position: 0.0
                    color: Theme.gradientTop
                }
                GradientStop {
                    position: 1.0
                    color: Theme.background
                }
            }
        }
        Text {
            anchors.fill: parent
            leftPadding: 16
            rightPadding: 16
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            text: control.title
            color: Theme.accentStrong
            font.pixelSize: 16
            font.bold: true
        }
    }

    footer: Item {
        implicitHeight: buttonsRow.implicitHeight + 24
        RowLayout {
            id: buttonsRow
            anchors.right: parent.right
            anchors.rightMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            MyButton {
                text: control.rejectText
                visible: control.cancelable
                implicitHeight: 40
                onClicked: control.reject()
            }

            MyButton {
                text: control.acceptText
                enabled: control.acceptEnabled
                implicitHeight: 40
                onClicked: control.accept()
            }
        }
    }
}
