import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material
import com.enhancetech.absences
import "qrc:/qml/."
import "../components"

Rectangle {
    id: gestionSections
    visible: true
    color: "transparent"

    MyMessageDialog {
        id: confirmDeleteSections
        acceptText: "Supprimer"
        title: "Supprimer les sections"
        text: "Supprimer les sections sélectionnées ?"
        informativeText: "Leurs modules, séances et présences seront également supprimés. "
                         + "Une section contenant des étudiants ne peut pas être supprimée."
        onAccepted: sectionModel.deleteSelected()
    }

    ColumnLayout {
        id: pageLayout
        anchors.fill: parent
        anchors.margins: 20
        spacing: 10

        // En-tête : année universitaire
        MyText {
            Layout.alignment: Qt.AlignRight
            text: "Année universitaire : " + (databaseManager.educationYear)[0]+" - "+(databaseManager.educationYear)[1]
            font.pixelSize: 18
        }

        MyGroupBox {
            Layout.fillWidth: true
            Layout.fillHeight: true
            title: qsTr("Gérer les sections")

            ColumnLayout {
                anchors.fill: parent
                spacing: 8

                // Ajout et suppression
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    MyTextField {
                        id: newSection
                        Layout.preferredWidth: 250
                        placeholderText: "Section"
                        onAccepted: btnAjouterSection.clicked()
                    }

                    MyButton {
                        id: btnAjouterSection
                        text: "Ajouter une section"
                        onClicked: {
                            if (newSection.text !== "") {
                                sectionModel.insertSection(newSection.text)
                                newSection.text = ""
                            }
                        }
                    }

                    // Pousse le bouton Supprimer vers la droite
                    Item {
                        Layout.fillWidth: true
                    }

                    MyButton {
                        text: "Supprimer"
                        enabled: sectionModel.selectedCount > 0
                        onClicked: {
                            confirmDeleteSections.open()
                        }
                    }
                }

                // Aide à l'utilisation de la liste
                Text {
                    text: "Clic : modifier le nom · Ctrl + clic : sélectionner pour suppression"
                    font.pixelSize: 12
                    color: Theme.textMuted
                }

                // Liste des sections
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    // Molette et pavé tactile actifs ; le glisser à la souris reste réservé aux clics
                    interactive: true
                    // Molette seule, pas de défilement au glisser (acceptedButtons : Qt 6.9 et plus ;
                    // avec Qt 6.8, la liste défile aussi au glisser)
                    Component.onCompleted: if ("acceptedButtons" in this) acceptedButtons = Qt.NoButton
                    boundsBehavior: Flickable.StopAtBounds
                    model: sectionModel
                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                    }
                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 40
                        border.color: Theme.border
                        color: model.selected ? Theme.selection : Theme.surface // Fond bleu si sélectionné
                        TextField {
                            id: sectionField
                            background: null
                            anchors.fill: parent
                            z: 0
                            anchors.margins: 2
                            text: valeur
                            focus: false
                            property bool cancelled: false

                            // La saisie rompt la liaison : la rétablir sur la valeur du modèle
                            // (nouveau nom si le renommage a réussi, ancien sinon)
                            function restoreBinding() {
                                text = Qt.binding(() => valeur)
                            }

                            Keys.onEscapePressed: {
                                cancelled = true
                                sectionField.focus = false   // déclenche onEditingFinished
                            }

                            onEditingFinished: {
                                // Échap : abandon ; valeur inchangée : rien à enregistrer
                                if (!cancelled && text !== valeur)
                                    sectionModel.updateSection(index, text)
                                cancelled = false
                                restoreBinding()
                                sectionField.z = 0
                                mouseSection.z = 1
                                sectionField.focus = false
                                sectionField.deselect()
                                mouseSection.focus = true
                            }
                        }

                        MouseArea {
                            id: mouseSection
                            anchors.fill: parent
                            z: 1
                            propagateComposedEvents: true
                            onClicked: function (mouse) {
                                if (mouse.modifiers & Qt.ControlModifier) {
                                    model.selected = !model.selected
                                } else {
                                    sectionModel.clearSelection()
                                    sectionField.forceActiveFocus()
                                    // sectionField.selectAll()
                                    mouseSection.focus = false
                                    sectionField.z = 1
                                    mouseSection.z = 0
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

