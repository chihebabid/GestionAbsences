import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material
import com.enhancetech.absences
import "qrc:/qml/."
import "../components"

Rectangle {
    id: moduleInterface
    color: "transparent"

    ModuleModel {
        id: moduleModel
        onErrorOccurred: message => databaseManager.reportError(message)
    }

    // Appelé par Main.qml à l'affichage de l'onglet
    function refresh() {
        updateListeModules()
    }

    MyMessageDialog {
        id: confirmDeleteModules
        acceptText: "Supprimer"
        title: "Supprimer les modules"
        text: "Supprimer les modules sélectionnés ?"
        informativeText: "Leurs séances et les présences saisies seront également supprimées."
        onAccepted: moduleModel.deleteSelected()
    }

    // Recharger les modules selon la section et le semestre sélectionnés
    function updateListeModules() {
        if (sectionCombo.currentIndex >= 0 && semestreCombo.currentIndex >= 0) {
            let sectionId = sectionModel.getSectionId(sectionCombo.currentIndex)
            let semestre = semestreCombo.model[semestreCombo.currentIndex]
            moduleModel.loadModulesForSection(sectionId, semestre)
        } else {
            // Aucune section (ex. toutes supprimées) : plus de modules
            moduleModel.loadModulesForSection(-1, -1)
        }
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

        // Sélection du semestre et de la section
        MyGroupBox {
            Layout.fillWidth: true
            title: qsTr("Sélectionner la section")

            RowLayout {
                width: parent.width
                spacing: 8

                MyText {
                    text: "Semestre :"
                }

                MyComboBox {
                    id: semestreCombo
                    Layout.preferredWidth: 100
                    model: [1, 2]
                    onCurrentIndexChanged: moduleInterface.updateListeModules()
                }

                Espacement {}

                MyText {
                    text: "Section :"
                }

                MyComboBox {
                    id: sectionCombo
                    selectFirst: true
                    Layout.fillWidth: true
                    textRole: "name"
                    model: sectionModel
                    onCurrentIndexChanged: moduleInterface.updateListeModules()
                }
            }
        }

        MyGroupBox {
            Layout.fillWidth: true
            Layout.fillHeight: true
            title: qsTr("Gérer les modules")

            ColumnLayout {
                anchors.fill: parent
                spacing: 8

                // Ajout et suppression
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    MyTextField {
                        id: newModule
                        Layout.preferredWidth: 250
                        placeholderText: "Module"
                        onAccepted: btnAjouterModule.clicked()
                    }

                    MyButton {
                        id: btnAjouterModule
                        text: "Ajouter un module"
                        // Un module doit être rattaché à une section
                        enabled: sectionCombo.currentIndex >= 0
                        onClicked: {
                            if (newModule.text !== "") {
                                let index = sectionCombo.currentIndex
                                let sectionId = sectionModel.getSectionId(index)
                                moduleModel.addModuleForSection(
                                            newModule.text, sectionId,
                                            semestreCombo.currentValue,
                                            databaseManager.educationYear[0])
                                newModule.text = ""
                            }
                        }
                    }

                    // Pousse le bouton Supprimer vers la droite
                    Item {
                        Layout.fillWidth: true
                    }

                    MyButton {
                        text: "Supprimer"
                        enabled: moduleModel.selectedCount > 0
                        onClicked: {
                            confirmDeleteModules.open()
                        }
                    }
                }

                // Aide à l'utilisation de la liste
                Text {
                    text: "Clic : modifier le nom · Ctrl + clic : sélectionner pour suppression"
                    font.pixelSize: 12
                    color: Theme.textMuted
                }

                // Liste affichant la liste des modules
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
                    model: moduleModel
                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                    }
                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 40
                        border.color: Theme.border
                        color: model.selected ? Theme.selection : Theme.surface // Fond bleu si sélectionné
                        TextField {
                            id: moduleField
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
                                moduleField.focus = false   // déclenche onEditingFinished
                            }

                            onEditingFinished: {
                                // Échap : abandon ; valeur inchangée : rien à enregistrer
                                if (!cancelled && text !== valeur)
                                    moduleModel.updateModule(index, text)
                                cancelled = false
                                restoreBinding()
                                moduleField.z = 0
                                mouseSection.z = 1
                                moduleField.focus = false
                                moduleField.deselect()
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
                                    moduleModel.clearSelection()
                                    moduleField.forceActiveFocus()
                                    mouseSection.focus = false
                                    moduleField.z = 1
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

