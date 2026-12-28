import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences
import "qrc:/qml/."

Rectangle {
    id: statistiquesInterface
    visible: true
    color: "transparent"

    StatisticsModel {
        id: statisticsModel
    }

    // Mêmes couleurs que les pastilles de l'Accueil et le détail de la Synthèse
    readonly property var presenceColors: ({
        "present": Theme.present,
        "absent": Theme.danger,
        "late": Theme.warning,
        "excused": Theme.excused,
        "unmarked": Theme.unmarked
    })

    // Mêmes seuils que les couleurs du tableau de la Synthèse
    function rateColor(rate) {
        return rate <= preferences.warningThreshold ? Theme.present : (rate <= preferences.criticalThreshold ? Theme.warning : Theme.danger)
    }

    // Statistiques de la sélection
    property var overview: ({})
    property var modules: []
    property var sessions: []
    property var students: []
    property var sections: []
    // Vrai pendant la reconstruction de la liste des modules (pas de rechargement)
    property bool updatingModules: false

    // Séances passées sans appel (non comptées comme effectuées)
    function unmarkedText(row) {
        let n = (row.past || 0) - (row.sessions || 0)
        return n > 0 ? n + " séance(s) passée(s) non pointée(s)" : ""
    }

    function selectedSectionId() {
        return sectionModel.getSectionId(sectionCombo.currentIndex)
    }

    function selectedSemestre() {
        return semestreCombo.currentIndex >= 0 ? semestreCombo.model[semestreCombo.currentIndex] : 1
    }

    // -1 : tous les modules de la section
    function selectedModuleId() {
        let modules = moduleCombo.model
        return moduleCombo.currentIndex > 0 && modules && moduleCombo.currentIndex < modules.length
                ? modules[moduleCombo.currentIndex].id : -1
    }

    // Modules de la section et du semestre (le module choisi est conservé s'il existe encore)
    function reloadModules() {
        let previous = selectedModuleId()
        let sectionId = selectedSectionId()
        modules = sectionId >= 0 ? statisticsModel.moduleStats(sectionId, selectedSemestre()) : []
        updatingModules = true
        moduleCombo.model = [{ "id": -1, "name": "Tous les modules" }].concat(
                    modules.map(m => ({ "id": m.id, "name": m.label })))
        let index = moduleCombo.model.findIndex(m => m.id === previous)
        moduleCombo.currentIndex = index >= 0 ? index : 0
        updatingModules = false
        reloadDetails()
    }

    function reloadDetails() {
        let sectionId = selectedSectionId()
        let semestre = selectedSemestre()
        let moduleId = selectedModuleId()
        if (sectionId < 0) {
            overview = ({})
            sessions = []
            students = []
        } else {
            overview = statisticsModel.overview(sectionId, semestre, moduleId)
            sessions = statisticsModel.sessionStats(sectionId, semestre, moduleId)
            students = statisticsModel.studentStats(sectionId, semestre, moduleId)
        }
        sections = statisticsModel.sectionStats(semestre)
    }

    // Vrai pendant la capture des blocs pour l'export PDF
    property bool exporting: false

    // Export PDF : capture de chaque bloc (deux fois la résolution de l'écran pour l'impression),
    // puis assemblage par PrinterManager. Captures successives : grabToImage est asynchrone
    function exportPdf() {
        let blocks = [keyFiguresRow, chartsRow, evolutionBox, rankingRow]
        let images = []
        exporting = true
        // Couleurs claires sur le papier, même en mode sombre
        Theme.forceLight = true
        let endCapture = function () {
            exporting = false
            Theme.forceLight = false
        }
        let grabNext = function (i) {
            if (i === blocks.length) {
                endCapture()
                let moduleName = moduleCombo.currentIndex >= 0 ? moduleCombo.currentText : "Tous les modules"
                let infos = [
                    "Année universitaire : " + databaseManager.educationYear[0] + " - " + databaseManager.educationYear[1]
                            + "    Semestre : " + selectedSemestre(),
                    "Section : " + sectionCombo.currentText + "    Module : " + moduleName,
                    "Édité le " + new Date().toLocaleDateString(Qt.locale("fr_FR"), "dd/MM/yyyy"),
                    definitionText.definition
                ]
                printerManage.exporterStatistiquesPdf("Statistiques des absences", infos, images)
                return
            }
            let block = blocks[i]
            let started = block.grabToImage(result => {
                // Le résultat lui-même : son image ne survit pas au passage par un tableau JS
                images.push(result)
                grabNext(i + 1)
            }, Qt.size(block.width * 2, block.height * 2))
            if (!started) {
                endCapture()
                exportError.open()
            }
        }
        // Laisser les graphiques se redessiner avec ces couleurs
        captureTimer.action = () => grabNext(0)
        captureTimer.start()
    }

    Timer {
        id: captureTimer
        property var action: null
        interval: 300
        onTriggered: action()
    }

    MyMessageDialog {
        id: exportError
        title: "Export PDF"
        text: "La capture des statistiques a échoué."
        cancelable: false
    }

    // Appelé par Main.qml à l'affichage de l'onglet : données à jour
    function refresh() {
        reloadModules()
    }

    Component.onCompleted: Qt.callLater(refresh)

    // Chiffre clé
    component KeyFigure: Rectangle {
        property string title
        property string value
        property color valueColor: Theme.accent
        Layout.fillWidth: true
        // Même hauteur pour toutes les cases de la rangée
        Layout.fillHeight: true
        implicitHeight: figureColumn.implicitHeight + 16
        radius: 5
        color: Theme.surface
        border.color: Theme.accent
        border.width: 2
        ColumnLayout {
            id: figureColumn
            anchors.centerIn: parent
            width: parent.width - 12
            spacing: 2
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: value
                font.pixelSize: 22
                font.bold: true
                color: valueColor
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: title
                font.pixelSize: 12
                color: Theme.textMuted
            }
        }
    }

    ScrollView {
        id: scroll
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            width: scroll.availableWidth
            spacing: 10

            // En-tête : année universitaire
            MyText {
                Layout.alignment: Qt.AlignRight
                Layout.topMargin: 20
                Layout.rightMargin: 20
                text: "Année universitaire : " + (databaseManager.educationYear)[0] + " - " + (databaseManager.educationYear)[1]
                font.pixelSize: 18
            }

            // Sélection
            MyGroupBox {
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                title: qsTr("Sélection")

                RowLayout {
                    anchors.fill: parent
                    spacing: 8

                    MyText {
                        text: "Semestre :"
                    }

                    MyComboBox {
                        id: semestreCombo
                        Layout.preferredWidth: 100
                        model: [1, 2]
                        onCurrentIndexChanged: statistiquesInterface.reloadModules()
                    }

                    MyText {
                        text: "Section :"
                    }

                    MyComboBox {
                        id: sectionCombo
                        selectFirst: true
                        Layout.fillWidth: true
                        Layout.preferredWidth: 150
                        textRole: "name"
                        model: sectionModel
                        onCurrentIndexChanged: statistiquesInterface.reloadModules()
                    }

                    MyText {
                        text: "Module :"
                    }

                    MyComboBox {
                        id: moduleCombo
                        Layout.fillWidth: true
                        Layout.preferredWidth: 200
                        textRole: "name"
                        model: []
                        onCurrentIndexChanged: {
                            if (!statistiquesInterface.updatingModules)
                                statistiquesInterface.reloadDetails()
                        }
                    }

                    MyButton {
                        id: btnExporterPdf
                        text: "Exporter PDF"
                        enabled: sectionCombo.currentIndex >= 0 && !statistiquesInterface.exporting
                        onClicked: statistiquesInterface.exportPdf()
                    }
                }
            }

            // Chiffres clés
            RowLayout {
                id: keyFiguresRow
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                spacing: 10

                KeyFigure {
                    // Effectuées : passées et pointées, comme dans la Synthèse
                    title: "Séances effectuées / planifiées"
                           + (unmarkedText(overview) !== "" ? "\n(" + ((overview.past || 0) - (overview.sessions || 0))
                                                                 + " passée(s) non pointée(s))" : "")
                    value: (overview.sessions || 0) + " / " + (overview.planned || 0)
                    valueColor: unmarkedText(overview) !== "" ? Theme.warning : Theme.accent
                }
                KeyFigure {
                    title: "Étudiants"
                    value: overview.students || 0
                }
                KeyFigure {
                    title: "Taux d'absence"
                    value: (overview.rate || 0).toFixed(1) + " %"
                    valueColor: statistiquesInterface.rateColor(overview.rate || 0)
                }
                KeyFigure {
                    title: "Étudiants > " + preferences.warningThreshold + " %"
                    value: overview.aboveWarning || 0
                    valueColor: (overview.aboveWarning || 0) > 0 ? Theme.warning : Theme.present
                }
                KeyFigure {
                    title: "Étudiants > " + preferences.criticalThreshold + " %"
                    value: overview.aboveCritical || 0
                    valueColor: (overview.aboveCritical || 0) > 0 ? Theme.danger : Theme.present
                }
            }

            Text {
                id: definitionText
                // Reprise dans l'en-tête du PDF
                readonly property string definition: preferences.rateDefinition
                                                     + ", sur les séances passées (tous types de séances)."
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: definition + " Survolez une barre ou un point pour le détail."
                font.pixelSize: 12
                color: Theme.textMuted
            }

            // Répartition et taux par module
            RowLayout {
                id: chartsRow
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                spacing: 10

                MyGroupBox {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    title: qsTr("Répartition des présences")

                    MyPieChart {
                        anchors.fill: parent
                        diameter: 150
                        // La part « Non marqué » couvre les séances passées non pointées
                        title: (overview.past || 0) + " séance(s) passée(s)"
                        emptyText: "Aucune séance passée"
                        slices: [
                            { "label": "Présent", "value": overview.present || 0, "color": presenceColors.present },
                            { "label": "Absent", "value": overview.absent || 0, "color": presenceColors.absent },
                            { "label": "Retard", "value": overview.late || 0, "color": presenceColors.late },
                            { "label": "Justifié", "value": overview.excused || 0, "color": presenceColors.excused },
                            { "label": "Non marqué", "value": overview.unmarked || 0, "color": presenceColors.unmarked }
                        ]
                    }
                }

                MyGroupBox {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    title: qsTr("Taux d'absence par module")

                    MyBarChart {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        emptyText: "Aucun module pour cette section et ce semestre"
                        bars: modules.map(m => ({
                            "label": m.label,
                            "value": m.rate,
                            "color": statistiquesInterface.rateColor(m.rate),
                            "bold": m.id === statistiquesInterface.selectedModuleId(),
                            "detail": m.absent + " absence(s) sur " + m.marked + " présence(s) saisie(s)\n"
                                      + m.sessions + " séance(s) effectuée(s) / " + m.planned + " planifiée(s)"
                                      + (unmarkedText(m) !== "" ? "\n" + unmarkedText(m) : "")
                        }))
                    }
                }
            }

            // Évolution par séance
            MyGroupBox {
                id: evolutionBox
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                title: qsTr("Évolution du taux d'absence par séance")

                MyLineChart {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    implicitHeight: 230
                    emptyText: "Aucune séance pointée"
                    thresholds: [{ "value": preferences.warningThreshold, "color": Theme.warning },
                                 { "value": preferences.criticalThreshold, "color": Theme.danger }]
                    // Séances pointées seulement : une séance sans appel aurait un taux nul trompeur
                    points: sessions.filter(s => s.marked > 0).map(s => ({
                        "label": s.label,
                        "value": s.rate,
                        "color": statistiquesInterface.rateColor(s.rate),
                        "detail": s.detail + "\n" + s.absent + " absent(s), " + s.late + " retard(s), "
                                  + s.excused + " justifié(s) sur " + s.marked
                    }))
                }
            }

            // Étudiants et sections
            RowLayout {
                id: rankingRow
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                Layout.bottomMargin: 20
                spacing: 10

                MyGroupBox {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    title: qsTr("Étudiants les plus absents")

                    MyBarChart {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        maxValue: 100
                        emptyText: "Aucune absence"
                        bars: students.filter(s => s.absent > 0).slice(0, 10).map(s => ({
                            "label": s.label,
                            "value": s.rate,
                            "color": statistiquesInterface.rateColor(s.rate),
                            "detail": "N° " + s.detail + " : " + s.absent + " absence(s), " + s.excused
                                      + " justifiée(s), " + s.late + " retard(s) sur " + s.marked + " présence(s) saisie(s)"
                        }))
                    }
                }

                MyGroupBox {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    title: qsTr("Comparaison des sections (semestre ") + selectedSemestre() + ")"

                    MyBarChart {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        emptyText: "Aucune section"
                        bars: sections.map(s => ({
                            "label": s.label,
                            "value": s.rate,
                            "color": statistiquesInterface.rateColor(s.rate),
                            "bold": s.id === statistiquesInterface.selectedSectionId(),
                            "detail": s.students + " étudiant(s) · " + s.sessions + " séance(s) effectuée(s) / "
                                      + s.planned + " planifiée(s)\n" + s.absent + " absence(s) sur "
                                      + s.marked + " présence(s) saisie(s)"
                                      + (unmarkedText(s) !== "" ? "\n" + unmarkedText(s) : "")
                        }))
                    }
                }
            }
        }
    }
}
