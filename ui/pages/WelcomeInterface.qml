import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences
import "qrc:/qml/."
import "../components"
import "../dialogs"
Rectangle {
    id: welcomeInterface
    width: parent.width
    height: parent.height
    color: "transparent"

    // Modèles et services non visuels
    ModuleModel {
        id: moduleModel
        onErrorOccurred: message => databaseManager.reportError(message)
    }

    // Étudiant cliqué dans les alertes, traité par Main.qml (fiche de l'étudiant)
    signal studentActivated(int studentId, int semestre)

    SessionPlanner {
        id: sessionPlanner
    }

    AgendaModel {
        id: agendaModel
    }

    // Alertes : séances passées sans appel et étudiants au-dessus du seuil critique
    property var missingSessions: []
    property var criticalStudents: []
    readonly property int recentCriticalCount: criticalStudents.filter(s => s.recent).length

    // Appel modifié depuis le dernier calcul des alertes, qui parcourt toute la base
    property bool alertsOutdated: false

    function refreshAlerts() {
        // Appel différé alors que la page vient d'être fermée avec la base
        if (closing || !databaseManager.isOpen())
            return
        alertsOutdated = false
        missingSessions = agendaModel.missingSessions()
        criticalStudents = agendaModel.criticalStudents()
    }

    // Ouvrir l'appel d'une séance (élément de AgendaModel) : semestre, section et module compris
    function openSession(session) {
        wSemestreCombo.currentIndex = wSemestreCombo.model.indexOf(session.semestre)
        wLSections.currentIndex = sectionModel.indexOfId(session.sectionId)
        updateListeModules()
        wModules.currentIndex = moduleModel.indexOfId(session.moduleId)
        if (session.state !== "planned")
            sessionModel.includePast = true
        // Le changement de module recharge les séances en différé : sélectionner à ce moment-là
        pendingSessionId = session.id
        Qt.callLater(welcomeInterface.updateListeSeances)
        startRollCall()
    }

    // Commencer l'appel au clavier ; la planification est repliée pour laisser la place à la liste
    function startRollCall() {
        plannerBox.collapsed = true
        rollCall.startRollCall()
    }

    readonly property var wModules: plannerBox.moduleCombo

    DeleteSessionDialog {
        id: confirmDeleteSession
        sessionPlanner: sessionPlanner
        onDeleteRequested: (sessionId, wholeSeries, followingOnly) =>
            welcomeInterface.deleteSession(sessionId, wholeSeries, followingOnly)
    }

    EditSessionDialog {
        id: editSessionDialog
        sessionPlanner: sessionPlanner
        onRescheduleRequested: request => welcomeInterface.reschedule(request)
    }

    AlertsDialog {
        id: alertsDialog
        missingSessions: welcomeInterface.missingSessions
        criticalStudents: welcomeInterface.criticalStudents
        onSessionActivated: session => welcomeInterface.openSession(session)
        onStudentActivated: (studentId, semestre) => welcomeInterface.studentActivated(studentId, semestre)
    }

    // Créneau déjà occupé pour la section : confirmation avant de planifier ou reprogrammer
    MyMessageDialog {
        id: confirmConflict
        title: "Créneau déjà occupé"
        text: "La section a déjà cours sur ce créneau :"
        acceptText: "Planifier quand même"
        // Action à exécuter si l'utilisateur confirme
        property var action: null
        onAccepted: {
            if (action)
                action()
            action = null
        }
        onRejected: action = null
    }

    // Exécute action, après confirmation si des séances de la section chevauchent le créneau
    // ou si des séances tombent un jour férié ou pendant les vacances (daysOff)
    function checkConflicts(conflicts, daysOff, action) {
        if (conflicts.length === 0 && daysOff.length === 0) {
            action()
            return
        }
        let list = lines => lines.slice(0, 8).join("\n")
                + (lines.length > 8 ? "\n… et " + (lines.length - 8) + " autre(s)" : "")
        confirmConflict.title = conflicts.length > 0 ? "Créneau déjà occupé" : "Jour sans cours"
        confirmConflict.text = conflicts.length > 0 ? "La section a déjà cours sur ce créneau :"
                                                    : "Jour férié ou vacances :"
        confirmConflict.informativeText = conflicts.length === 0 ? list(daysOff)
                : list(conflicts) + (daysOff.length > 0 ? "\n\nJour férié ou vacances :\n" + list(daysOff) : "")
        confirmConflict.action = action
        confirmConflict.open()
    }

    // Après rechargement des séances, l'indice courant ne désigne plus la même séance
    function deselectSession() {
        listeSeances.currentIndex = -1
    }

    // Sélectionner la séance d'identifiant sessionId (ex. après planification)
    function selectSession(sessionId) {
        let index = sessionModel.indexOfId(sessionId)
        if (index < 0 && !sessionModel.includePast) {
            // Séance planifiée dans le passé : afficher les séances passées
            sessionModel.includePast = true
            index = sessionModel.indexOfId(sessionId)
        }
        deselectSession()
        listeSeances.currentIndex = index
    }

    // Séance à resélectionner au prochain rechargement des séances (-1 : aucune)
    property int pendingSessionId: -1

    // N'afficher que les séances du semestre, de la section et du module sélectionnés
    function updateListeSeances() {
        // Appel différé alors que la page vient d'être fermée avec la base
        if (closing || !databaseManager.isOpen())
            return
        if (wSemestreCombo.currentIndex < 0 || wLSections.currentIndex < 0)
            return
        let sectionId = wLSections.model.getSectionId(wLSections.currentIndex)
        let semestre = wSemestreCombo.model[wSemestreCombo.currentIndex]
        let moduleId = wModules.currentIndex >= 0 ? wModules.model.getId(
                                                        wModules.currentIndex) : -1
        // Séance demandée, sinon celle déjà sélectionnée : un second rechargement ne la perd pas
        let sessionId = pendingSessionId >= 0 ? pendingSessionId
                      : (listeSeances.currentIndex >= 0 ? sessionModel.getId(listeSeances.currentIndex) : -1)
        pendingSessionId = -1
        sessionModel.setFilter(sectionId, semestre, moduleId)
        deselectSession()
        if (sessionId >= 0)
            listeSeances.currentIndex = sessionModel.indexOfId(sessionId)
    }

    // Appelé par Main.qml à l'affichage de l'onglet : modules et séances à jour,
    // en conservant le module et la séance sélectionnés
    function refresh() {
        let moduleId = wModules.currentIndex >= 0 ? moduleModel.getId(wModules.currentIndex) : -1
        pendingSessionId = listeSeances.currentIndex >= 0 ? sessionModel.getId(listeSeances.currentIndex) : -1
        updateListeModules()
        let index = moduleModel.indexOfId(moduleId)
        wModules.currentIndex = index >= 0 ? index : (wModules.count > 0 ? 0 : -1)
        refreshAlerts()
    }

    property bool closing: false
    Component.onCompleted: refreshAlerts()
    Component.onDestruction: closing = true

    // Supprimer une séance, les suivantes ou toute la série
    function deleteSession(sessionId, wholeSeries, followingOnly) {
        if (wholeSeries) {
            if (sessionPlanner.removeSeries(sessionId, followingOnly) < 0)
                databaseManager.reportError("La série n'a pas pu être supprimée.")
            sessionModel.loadSessions()
            deselectSession()
        } else if (sessionModel.removeSession(sessionModel.indexOfId(sessionId))) {
            deselectSession()
        } else {
            databaseManager.reportError("La séance n'a pas pu être supprimée.")
        }
        refreshAlerts()
    }

    // Reprogrammer une séance (request : voir EditSessionDialog)
    function reschedule(request) {
        let r = request
        let moduleId = wModules.currentIndex >= 0 ? moduleModel.getId(wModules.currentIndex) : -1
        let conflicts = r.wholeSeries ? sessionPlanner.findSeriesConflicts(r.sessionId, r.date, r.start, r.duration, r.followingOnly)
                      : (moduleId >= 0 ? sessionPlanner.findConflicts(moduleId, r.date, r.start, r.duration, 1, r.sessionId) : [])
        let daysOff = r.wholeSeries ? sessionPlanner.findSeriesDaysOff(r.sessionId, r.date, r.followingOnly)
                                    : sessionPlanner.findDaysOff(r.date)
        checkConflicts(conflicts, daysOff, () => {
            let ok = r.wholeSeries ? sessionPlanner.rescheduleSeries(r.sessionId, r.date, r.start, r.duration, r.followingOnly)
                                   : sessionModel.rescheduleSession(sessionModel.indexOfId(r.sessionId), r.date, r.start, r.duration)
            if (ok) {
                if (r.wholeSeries)
                    sessionModel.loadSessions()
                selectSession(r.sessionId)
                refreshAlerts()
            } else {
                databaseManager.reportError("Impossible de reprogrammer la séance : vérifiez la date (jj/mm/aaaa).")
            }
        })
    }

    // Planifier une séance, répétée ou non (request : voir SessionPlannerBox)
    function plan(request) {
        let r = request
        let conflicts = sessionPlanner.findConflicts(r.moduleId, r.date, r.start, r.duration, r.weeks, -1, r.skipDaysOff)
        let daysOff = sessionPlanner.findDaysOff(r.date, r.weeks)
        if (r.skipDaysOff && daysOff.length >= r.weeks) {
            databaseManager.reportError("Toutes ces séances tombent un jour férié ou pendant les vacances.")
            return
        }
        checkConflicts(conflicts, r.skipDaysOff ? [] : daysOff, () => {
            let sessionId = sessionPlanner.addSession(r.moduleId, r.typeId, r.date, r.start, r.duration, r.weeks, r.skipDaysOff)
            sessionModel.loadSessions()
            if (sessionId >= 0) {
                selectSession(sessionId)
                refreshAlerts()
            } else {
                deselectSession()
                databaseManager.reportError("La séance n'a pas pu être planifiée.")
            }
        })
    }

    // Créneau choisi dans le calendrier : planification préremplie (section -1 : inchangée)
    function planAt(date, minutes, sectionId) {
        let index = sectionId >= 0 ? sectionModel.indexOfId(sectionId) : -1
        if (index >= 0)
            wLSections.currentIndex = index
        pageFlickable.contentY = 0
        plannerBox.prefill(date, minutes)
    }

    // Recharger les modules selon le semestre et la section sélectionnés
    function updateListeModules() {
        if (wSemestreCombo.currentIndex >= 0 && wLSections.currentIndex >= 0) {
            let sectionId = wLSections.model.getSectionId(
                    wLSections.currentIndex)
            let semestre = wSemestreCombo.model[wSemestreCombo.currentIndex]
            wModules.model.loadModulesForSection(sectionId, semestre)
            // Le module courant peut avoir changé sans signal (même indice)
            Qt.callLater(welcomeInterface.updateListeSeances)
        } else {
            // Aucune section (ex. toutes supprimées) : plus de modules ni de séances
            wModules.model.loadModulesForSection(-1, -1)
            sessionModel.clear()
            deselectSession()
        }
    }

    // Défilement si la fenêtre est trop basse pour toute la page
    Flickable {
        id: pageFlickable
        anchors.fill: parent
        anchors.margins: 20
        contentHeight: pageLayout.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

        ColumnLayout {
            id: pageLayout
            width: pageFlickable.width
            height: Math.max(pageFlickable.height, implicitHeight)
            spacing: 10

            // En-tête : alertes et année universitaire
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                // Alertes : séances à régulariser et étudiants au-dessus du seuil critique
                AlertsBanner {
                    Layout.fillWidth: true
                    missingCount: missingSessions.length
                    criticalCount: criticalStudents.length
                    recentCount: recentCriticalCount
                    onClicked: tab => alertsDialog.show(tab)
                }

                Item {
                    Layout.fillWidth: true
                    visible: missingSessions.length === 0 && criticalStudents.length === 0
                }

                MyText {
                    text: "Année universitaire : " + (databaseManager.educationYear)[0]+" - "+(databaseManager.educationYear)[1]
                    font.pixelSize: 18
                }
            }

            // Sélection du semestre et de la section
            MyGroupBox {
                id: groupSemestre
                Layout.fillWidth: true
                title: qsTr("Sélectionner la section")

                RowLayout {
                    width: parent.width
                    spacing: 8

                    MyText {
                        text: "Semestre :"
                    }

                    MyComboBox {
                        id: wSemestreCombo
                        Layout.preferredWidth: 100
                        model: [1, 2]
                        onCurrentIndexChanged: welcomeInterface.updateListeModules()
                    }

                    Espacement {}

                    MyText {
                        text: "Section :"
                    }

                    MyComboBox {
                        id: wLSections
                        selectFirst: true
                        Layout.fillWidth: true
                        textRole: "name"
                        model: sectionModel
                        onCurrentIndexChanged: welcomeInterface.updateListeModules()
                    }
                }
            }

            // Planification d'une séance
            SessionPlannerBox {
                id: plannerBox
                Layout.fillWidth: true
                moduleModel: moduleModel
                sessionPlanner: sessionPlanner
                onPlanRequested: request => welcomeInterface.plan(request)
                Connections {
                    target: plannerBox.moduleCombo
                    function onCurrentIndexChanged() { Qt.callLater(welcomeInterface.updateListeSeances) }
                }
            }

            // Liste des séances et marquage des absences
            MyGroupBox {
                id: lSessions
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 400
                title: qsTr("Marquer les absences")

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8

                    // Sélection de la séance et actions
                    RowLayout {
                        id: selectionSeance
                        Layout.fillWidth: true
                        spacing: 8

                        MyText {
                            text: "Séance :"
                        }

                        CheckBox {
                            id: chkPastSessions
                            text: "Voir les séances passées"
                            checked: sessionModel.includePast
                            onToggled: {
                                sessionModel.includePast = checked
                                deselectSession()
                            }
                        }

                        MyComboBox {
                            id: listeSeances
                            Layout.fillWidth: true
                            model: sessionModel

                            onCurrentIndexChanged: {
                                btnSupprimer.enabled = currentIndex !== -1
                                btnImprimer.enabled = btnSupprimer.enabled
                                if (model) {
                                    model.setSelectedIndex(currentIndex)
                                }
                                // Aucune séance sélectionnée (ex. après rechargement du modèle) : on vide la liste
                                if (absenceModel) {
                                    absenceModel.loadEtudiantsForSeance(
                                                currentIndex !== -1 ? sessionModel.getId(
                                                                          currentIndex) : -1)
                                }
                                rollCall.resetPosition()
                                // L'appel de la séance quittée a été modifié
                                if (welcomeInterface.alertsOutdated)
                                    Qt.callLater(welcomeInterface.refreshAlerts)
                            }
                            // Séance choisie par l'utilisateur : l'appel peut commencer au clavier
                            onActivated: welcomeInterface.startRollCall()
                        }

                        MyButton {
                            id: btnEditer
                            text: "Éditer"
                            enabled: listeSeances.currentIndex !== -1
                            Layout.preferredHeight: listeSeances.height
                            topInset: 0
                            bottomInset: 0
                            onClicked: {
                                editSessionDialog.show(sessionModel.getId(listeSeances.currentIndex),
                                                       sessionModel.sessionInfo(listeSeances.currentIndex))
                            }
                        }

                        MyButton {
                            id: btnSupprimer
                            text: "Supprimer"
                            enabled: false
                            Layout.preferredHeight: listeSeances.height
                            topInset: 0
                            bottomInset: 0
                            onClicked: {
                                confirmDeleteSession.show(sessionModel.getId(listeSeances.currentIndex))
                            }
                        }

                        MyButton {
                            id: btnImprimer
                            text: "Imprimer"
                            enabled: false
                            Layout.preferredHeight: listeSeances.height
                            topInset: 0
                            bottomInset: 0
                            onClicked: {
                                printerManage.startPrinting("absence")
                            }
                        }
                    }

                    RollCallTable {
                        id: rollCall
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        sessionSelected: listeSeances.currentIndex !== -1
                        onPresenceChanged: alertsOutdated = true
                        onCallReset: refreshAlerts()
                    }
                }
            }
        }
    }
}
