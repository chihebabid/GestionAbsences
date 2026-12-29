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
    onClosed: updateChecker.reset()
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

        Label {
            text: "Version " + Qt.application.version
            font.pixelSize: 14
            Layout.alignment: Qt.AlignHCenter
        }

        // Project Details
        Label {
            text: "Projet open-source sous licence GNU GPL v3, sans aucune garantie"
            font.pixelSize: 12
            Layout.alignment: Qt.AlignHCenter
        }

        // Licences
        Label {
            text: "Utilise Qt 6 (GNU LGPL v3). Les textes des licences sont livrés avec l'application, dans le dossier « licences »."
            font.pixelSize: 12
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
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

        // Mises à jour
        MyButton {
            text: updateChecker.updateAvailable ? "Télécharger la nouvelle version" : "Rechercher les mises à jour"
            enabled: !updateChecker.checking
            implicitHeight: 40
            Layout.alignment: Qt.AlignHCenter
            onClicked: updateChecker.updateAvailable ? updateChecker.openDownloadPage() : updateChecker.check()
        }

        Label {
            text: updateChecker.message
            visible: text !== ""
            font.pixelSize: 12
            font.bold: updateChecker.updateAvailable
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
        }

        // Spacer to push content to the center
        Item {
            Layout.fillHeight: true
        }
    }
}
