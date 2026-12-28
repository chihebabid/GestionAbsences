import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Dialogs
import com.enhancetech.absences
import "qrc:/qml/."
import "../components"
import "../dialogs"


Rectangle {
    id: gestionEtudiants
    color: "transparent"

    // Bouton « Fiche » d'un étudiant, traité par Main.qml (semestre 0 : semestre en cours)
    signal studentActivated(int studentId, int semestre)

    FileDialog {
        id: fileDialog
        title: "Choisir un fichier"
        nameFilters: ["Fichiers csv (*.csv)", "Tous les fichiers (*)"]
        onAccepted: importDialog.show(selectedFile, sectionModel.getSectionId(sectionCombo.currentIndex),
                                      sectionCombo.currentText)
        onRejected: {
            console.log("Sélection annulée");
        }
    }

    ImportStudentsDialog {
        id: importDialog
    }

    // Recherche dans la liste des étudiants
    StudentFilterProxyModel {
        id: studentProxy
        sourceModel: studentManager.mModel
        searchRoles: ["inscri", "nom", "prenom"]
        filterText: searchEtudiants.text
        // Les étudiants masqués ne doivent pas rester sélectionnés (Supprimer)
        onFilterTextChanged: studentManager.mModel.clearSelection()
    }

    // Appelé par Main.qml à l'affichage de l'onglet
    function refresh() {
        loadStudents()
    }

    // Étudiants de la section affichée dans la liste (table vide si aucune section)
    function loadStudents() {
        studentManager.fetchForSection(sectionModel.getSectionId(sectionCombo.currentIndex))
    }

    // Sections rechargées (ouverture d'une base) : l'index peut rester inchangé,
    // onCurrentIndexChanged ne suffit donc pas. Qt.callLater : après la mise à jour de la liste
    Connections {
        target: sectionModel
        function onModelReset() {
            Qt.callLater(gestionEtudiants.loadStudents)
        }
    }

    // Ajout d'un étudiant sans passer par un fichier CSV
    MyDialog {
        id: addStudentDialog
        title: "Ajouter un étudiant"
        acceptText: "Ajouter"

        function clearFields() {
            fInscri.text = ""
            fNom.text = ""
            fPrenom.text = ""
            fMail.text = ""
        }

        GridLayout {
            columns: 2
            columnSpacing: 8
            rowSpacing: 8
            MyText { text: "N˚ inscription* :" }
            MyTextField { id: fInscri; Layout.preferredWidth: 250 }
            MyText { text: "Nom* :" }
            MyTextField { id: fNom; Layout.preferredWidth: 250 }
            MyText { text: "Prénom :" }
            MyTextField { id: fPrenom; Layout.preferredWidth: 250 }
            MyText { text: "E-mail :" }
            MyTextField { id: fMail; Layout.preferredWidth: 250 }
        }

        onAccepted: {
            let sectionId = sectionModel.getSectionId(sectionCombo.currentIndex)
            studentManager.addStudent(sectionId, fInscri.text, fNom.text, fPrenom.text, fMail.text)
        }
    }

    MyMessageDialog {
        id: confirmDeleteStudents
        acceptText: "Supprimer"
        title: "Supprimer les étudiants"
        text: "Supprimer les étudiants sélectionnés ?"
        informativeText: "Leurs présences seront également supprimées."
        onAccepted: studentManager.deleteSelected()
    }

    ColumnLayout {
        id: pageLayout
        anchors.fill: parent
        anchors.margins: 20
        spacing: 10

        // En-tête : année universitaire
        MyText {
            Layout.alignment: Qt.AlignRight
            text: "Année universitaire : " + (databaseManager.educationYear)[0] + " - " + (databaseManager.educationYear)[1]
            font.pixelSize: 18
        }

        MyGroupBox {
            Layout.fillWidth: true
            Layout.fillHeight: true
            title: qsTr("Gérer les étudiants")

            ColumnLayout {
                anchors.fill: parent
                spacing: 8

                // Sélection de la section et actions
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    MyText {
                        text: "Section :"
                    }

                    MyComboBox {
                        id: sectionCombo
                        selectFirst: true
                        Layout.preferredWidth: 250
                        textRole: "name"
                        model: sectionModel
                        // Aussi à l'ouverture de la page (première section sélectionnée d'office)
                        onCurrentIndexChanged: gestionEtudiants.loadStudents()
                    }

                    MyTextField {
                        id: searchEtudiants
                        Layout.fillWidth: true
                        placeholderText: "Rechercher (nom, prénom, n° d'inscription)"
                    }

                    MyButton {
                        id: bAjouter
                        text: "Ajouter"
                        enabled: sectionCombo.currentIndex >= 0
                        onClicked: {
                            addStudentDialog.clearFields()
                            addStudentDialog.open()
                        }
                    }

                    MyButton {
                        id: bImporter
                        text: "Importer"
                        enabled: sectionCombo.currentIndex >= 0
                        onClicked: {
                            fileDialog.open();
                        }
                    }

                    MyButton {
                        id: bSupprimer
                        text: "Supprimer"
                        enabled: studentManager.mModel.selectedCount > 0
                        onClicked: {
                            confirmDeleteStudents.open();
                        }
                    }
                }

                // Aide à l'utilisation du tableau
                Text {
                    text: "Clic : modifier une cellule · Ctrl + clic : sélectionner l'étudiant"
                    font.pixelSize: 12
                    color: Theme.textMuted
                }

                // Tableau des étudiants (en-tête + lignes)
                ColumnLayout {
                    id: myColumnEtudiants
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 1
                    // Largeurs des colonnes, espacement entre colonnes déduit
                    readonly property int columnSpacing: 1
                    property var columnWidths: {
                        let w = myColumnEtudiants.width - 3 * columnSpacing
                        return [w * .2, w * .3, w * .3, w * .2]
                    }

                    Row {
                        id: header
                        Layout.fillWidth: true
                        height: 36
                        spacing: myColumnEtudiants.columnSpacing

                        Repeater {
                            model: ["N˚ inscription", "Nom", "Prénom", "E-mail"]
                            Rectangle {
                                width: myColumnEtudiants.columnWidths[index]
                                height: parent.height
                                color: Theme.accentFill
                                border.color: Theme.border
                                border.width: 1
                                Text {
                                    anchors.centerIn: parent
                                    text: modelData
                                    font.pixelSize: 14
                                    font.bold: true
                                    color: Theme.accentText
                                }
                            }
                        }
                    }

                    MyTableView {
                        id: tableEtudiants
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        property bool toRevert: false
                        model: studentProxy
                        leftMargin: 0
                        rightMargin: 0
                        columnSpacing: myColumnEtudiants.columnSpacing
                        // Molette et pavé tactile actifs ; le glisser à la souris reste réservé aux clics
                        interactive: true
                        // Molette seule, pas de défilement au glisser (acceptedButtons : Qt 6.9 et plus ;
                        // avec Qt 6.8, la liste défile aussi au glisser)
                        Component.onCompleted: if ("acceptedButtons" in this) acceptedButtons = Qt.NoButton
                        delegate: Rectangle {
                            implicitHeight: 40
                            border.color: Theme.border
                            border.width: 1
                            color: model.selected ? Theme.selection : Theme.surface
                            required property int row
                            // Valeur enregistrée de la cellule
                            readonly property string modelValue: {
                                switch (column) {
                                    case 0:
                                        return model.inscri;
                                    case 1:
                                        return model.nom;
                                    case 2:
                                        return model.prenom;
                                    case 3:
                                        return model.mail;
                                    default:
                                        return "";
                                }
                            }
                            TextField {
                                id: sectionField
                                background: null
                                anchors.fill: parent
                                anchors.margins: 0
                                color: Theme.text
                                z: mouseSection.enabled ? 0 : 1  // Show when editing
                                text: modelValue
                                property bool cancelled: false

                                // La saisie rompt la liaison : la rétablir sur la valeur du modèle
                                function restoreBinding() {
                                    text = Qt.binding(() => modelValue);
                                }
                                selectByMouse: true
                                focus: false
                                enabled: !mouseSection.enabled  // Disable when mouse is active

                                onEditingFinished: {
                                    // Échap : abandon ; valeur inchangée : rien à enregistrer
                                    if (!cancelled && text !== modelValue) {
                                        // -1 : la ligne n'existe plus (filtre modifié pendant la saisie)
                                        let id_student = studentManager.mModel.getStudentId(studentProxy.sourceRow(row));
                                        if (id_student >= 0)
                                            studentManager.updateStudent(id_student, column, text);
                                    }
                                    cancelled = false;
                                    // Valeur enregistrée, ou ancienne valeur si la modification a échoué
                                    restoreBinding();
                                    sectionField.deselect();
                                    sectionField.focus = false;
                                    mouseSection.enabled = true;
                                }

                                Keys.onEscapePressed: {
                                    cancelled = true;
                                    restoreBinding();
                                    focus = false;
                                    mouseSection.enabled = true;
                                }

                                onFocusChanged: {
                                    if (focus) {
                                        mouseSection.enabled = false;
                                    }
                                }
                            }

                            MouseArea {
                                id: mouseSection
                                anchors.fill: parent
                                z: enabled ? 1 : 0  // On top when enabled
                                propagateComposedEvents: true
                                enabled: true  // Start enabled

                                onClicked: mouse => {
                                    if (mouse.modifiers & Qt.ControlModifier) {
                                        model.selected = !model.selected;
                                    } else {
                                        studentManager.mModel.clearSelection();
                                        // Disable self, enable text field
                                        mouseSection.enabled = false;
                                        sectionField.forceActiveFocus();
                                        sectionField.selectAll();
                                    }
                                }
                            }

                            // Fiche de l'étudiant, tous modules
                            ReportButton {
                                z: 2
                                visible: column === 0 && mouseSection.enabled
                                onClicked: gestionEtudiants.studentActivated(
                                               studentManager.mModel.getStudentId(studentProxy.sourceRow(row)), 0)
                            }
                        }
                    }
                }
            }
        }
    }
}

