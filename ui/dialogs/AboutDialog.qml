import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences
import "qrc:/qml/."

MyDialog {
    id: aboutDialog
    title: "À propos de Gestion des Absences"
    cancelable: false
    width: 400
    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        // Application Icon or Logo (optional)
        Image {
            source: "qrc:/icons/enhance.png" // Replace with your icon path
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 80
            Layout.preferredHeight: 64
            visible: source !== ""
        }

        // Application Name
        Label {
            text: "Gestion des Absences"
            color: Theme.accent
            font.pixelSize: 18
            font.bold: true
            Layout.alignment: Qt.AlignHCenter
        }

        // Version (optional, can be customized)
        Label {
            text: "Version 1.0.0 Alpha"
            font.pixelSize: 14
            Layout.alignment: Qt.AlignHCenter
        }

        // Project Details
        Label {
            text: "Projet open-source sous licence GNU GPL v3"
            font.pixelSize: 12
            Layout.alignment: Qt.AlignHCenter
        }

        // Company
        Label {
            text: "Entreprise : EnhanceTech"
            font.pixelSize: 12
            Layout.alignment: Qt.AlignHCenter
        }

        // Developer
        Label {
            text: "Développeur : Chiheb Ameur ABID"
            font.pixelSize: 12
            Layout.alignment: Qt.AlignHCenter
        }

        // Spacer to push content to the center
        Item {
            Layout.fillHeight: true
        }
    }
}
