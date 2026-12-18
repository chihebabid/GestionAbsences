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
    }

    SessionPlanner {
        id: sessionPlanner
    }

    // Recherche dans la liste des étudiants de la séance
    StudentFilterProxyModel {
        id: absenceProxy
        sourceModel: absenceModel
        searchRoles: ["inscri", "nom", "prenom"]
        filterText: searchAbsences.text
    }

    // Couleur de chaque état de présence (identifiants de la table presence)
    readonly property var presenceColors: ({
        2: "#2e7d32",   // Présent
        3: "#c62828",   // Absent
        4: "#ef6c00",   // Retard
        5: "#1565c0"    // Justifié
    })
    readonly property int unmarkedPresenceId: 1
    readonly property int presentPresenceId: 2

    PopupDate {
        id: calendarPopup
    }

    MyMessageDialog {
        id: confirmDeleteSession
        acceptText: "Supprimer"
        title: "Supprimer la séance"
        text: "Supprimer la séance sélectionnée ?"
        informativeText: "Les présences saisies pour cette séance seront également supprimées."
        onAccepted: {
            if (sessionModel.removeSession(listeSeances.currentIndex)) {
                deselectSession()
            }
        }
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
    function checkConflicts(conflicts, action) {
        if (conflicts.length === 0) {
            action()
            return
        }
        let shown = conflicts.slice(0, 8)
        confirmConflict.informativeText = shown.join("\n")
                + (conflicts.length > shown.length ? "\n… et " + (conflicts.length - shown.length) + " autre(s)" : "")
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
        if (wSemestreCombo.currentIndex < 0 || wLSections.currentIndex < 0)
            return
        let sectionId = wLSections.model.getSectionId(wLSections.currentIndex)
        let semestre = wSemestreCombo.model[wSemestreCombo.currentIndex]
        let moduleId = wModules.currentIndex >= 0 ? wModules.model.getId(
                                                        wModules.currentIndex) : -1
        sessionModel.setFilter(sectionId, semestre, moduleId)
        deselectSession()
        if (pendingSessionId >= 0) {
            listeSeances.currentIndex = sessionModel.indexOfId(pendingSessionId)
            pendingSessionId = -1
        }
    }

    // Appelé par Main.qml à l'affichage de l'onglet : modules et séances à jour,
    // en conservant le module et la séance sélectionnés
    function refresh() {
        let moduleId = wModules.currentIndex >= 0 ? moduleModel.getId(wModules.currentIndex) : -1
        pendingSessionId = listeSeances.currentIndex >= 0 ? sessionModel.getId(listeSeances.currentIndex) : -1
        updateListeModules()
        let index = moduleModel.indexOfId(moduleId)
        wModules.currentIndex = index >= 0 ? index : (wModules.count > 0 ? 0 : -1)
    }

    // Reprogrammer la séance sélectionnée
    MyDialog {
        id: editSessionDialog
        title: "Reprogrammer la séance"
        acceptText: "Enregistrer"

        function load() {
            let info = sessionModel.sessionInfo(listeSeances.currentIndex)
            editDate.text = info.date
            let parts = info.start.split(":")
            editStart.value = parseInt(parts[0]) * 60 + parseInt(parts[1])
            editDuration.value = info.duration
        }

        GridLayout {
            columns: 2
            columnSpacing: 8
            rowSpacing: 8
            MyText { text: "Date :" }
            MyTextField {
                id: editDate
                Layout.preferredWidth: 140
                placeholderText: "jj/mm/aaaa"
                validator: RegularExpressionValidator { regularExpression: /\d{2}\/\d{2}\/\d{4}/ }
            }
            MyText { text: "Heure début :" }
            MySpinBox {
                id: editStart
                Layout.preferredWidth: 140
                from: 8 * 60
                to: 18 * 60
                stepSize: 15
                textFromValue: timeSpin.textFromValue
                valueFromText: timeSpin.valueFromText
            }
            MyText { text: "Durée :" }
            MySpinBox {
                id: editDuration
                Layout.preferredWidth: 140
                from: 15
                to: 3 * 60
                stepSize: 15
                textFromValue: dureeSpin.textFromValue
                valueFromText: dureeSpin.valueFromText
            }
        }

        onAccepted: {
            let sessionId = sessionModel.getId(listeSeances.currentIndex)
            let h = Math.floor(editStart.value / 60)
            let m = editStart.value % 60
            let start = Qt.formatTime(new Date(0, 0, 0, h, m), "hh:mm")
            let index = listeSeances.currentIndex
            let date = editDate.text
            let duration = editDuration.value
            let moduleId = wModules.currentIndex >= 0 ? moduleModel.getId(wModules.currentIndex) : -1
            let conflicts = moduleId >= 0
                    ? sessionPlanner.findConflicts(moduleId, date, start, duration, 1, sessionId) : []
            checkConflicts(conflicts, () => {
                if (sessionModel.rescheduleSession(index, date, start, duration)) {
                    selectSession(sessionId)
                } else {
                    databaseManager.reportError("Impossible de reprogrammer la séance : vérifiez la date (jj/mm/aaaa).")
                }
            })
        }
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
        MyGroupBox {
            id: groupSeance
            Layout.fillWidth: true
            title: qsTr("Planifier une séance")

            ColumnLayout {
                width: parent.width
                spacing: 8

                // Module et type de cours
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    MyText {
                        text: "Module :"
                    }

                    MyComboBox {
                        id: wModules
                        selectFirst: true
                        Layout.fillWidth: true
                        // Largeur indépendante du nom du module le plus long
                        Layout.preferredWidth: 200
                        textRole: "name"
                        model: moduleModel
                        onCurrentIndexChanged: {
                            btnPlanifier.enabled = currentIndex !== -1
                            Qt.callLater(welcomeInterface.updateListeSeances)
                        }
                    }

                    MyText {
                        text: "Type :"
                    }

                    MyComboBox {
                        id: courseTypeCombo
                        selectFirst: true
                        Layout.preferredWidth: 120
                        textRole: "name"
                        model: courseTypeModel
                        currentIndex: 0
                        onCurrentIndexChanged: {
                            console.log("Type de cours sélectionné :",
                                        courseTypeCombo.currentText)
                        }
                    }
                }

                // Date, horaire et validation
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    MyText {
                        text: "Date :"
                    }

                    MyTextField {
                        id: dateField
                        Layout.preferredWidth: 120
                        // Rétrécit si la fenêtre est étroite
                        Layout.fillWidth: true
                        Layout.minimumWidth: 100
                        Layout.maximumWidth: 120
                        text: Qt.formatDate(new Date(), "dd/MM/yyyy")
                        MouseArea {
                            anchors.fill: dateField
                            //cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                calendarPopup.open()
                            }
                        }
                    }

                    MyText {
                        text: "Heure début :"
                    }

                    MySpinBox {
                        id: timeSpin
                        Layout.preferredWidth: 120
                        // Rétrécit si la fenêtre est étroite
                        Layout.fillWidth: true
                        Layout.minimumWidth: 100
                        Layout.maximumWidth: 120
                        from: 8 * 60 // 08:00 en minutes
                        to: 18 * 60 // 18:00 en minutes
                        stepSize: 15 // Pas de 15 minutes
                        value: from // Initialiser à 08:00
                        // Affichage formaté
                        textFromValue: function (value, locale) {
                            let h = Math.floor(value / 60)
                            let m = value % 60
                            return Qt.formatTime(new Date(0, 0, 0, h, m), "hh:mm")
                        }

                        valueFromText: function (text, locale) {
                            let parts = text.split(":")
                            return parseInt(parts[0]) * 60 + parseInt(parts[1])
                        }

                        onValueChanged: {
                            console.log("Heure sélectionnée :",
                                        textFromValue(value))
                        }
                        Component.onCompleted: {
                            // Heure courante
                            let now = new Date()
                            let currentMinutes = now.getHours(
                                    ) * 60 + now.getMinutes()

                            // Arrondi au multiple de 15 le plus proche
                            let rounded = Math.round(currentMinutes / 15) * 15

                            // Limiter dans l’intervalle autorisé
                            if (rounded < from)
                                value = from
                            else if (rounded > to)
                                value = to
                            else
                                value = rounded
                        }
                    }

                    MyText {
                        text: "Durée :"
                    }

                    MySpinBox {
                        id: dureeSpin
                        Layout.preferredWidth: 120
                        // Rétrécit si la fenêtre est étroite
                        Layout.fillWidth: true
                        Layout.minimumWidth: 100
                        Layout.maximumWidth: 120
                        from: 0 // 0 minute
                        to: 3 * 60 // 3 heures en minutes
                        stepSize: 15 // Pas de 15 minutes
                        value: from
                        // Affichage formaté
                        textFromValue: function (value, locale) {
                            let h = Math.floor(value / 60)
                            let m = value % 60
                            return Qt.formatTime(new Date(0, 0, 0, h, m), "hh:mm")
                        }

                        valueFromText: function (text, locale) {
                            let parts = text.split(":")
                            return parseInt(parts[0]) * 60 + parseInt(parts[1])
                        }

                        onValueChanged: {
                            console.log("Durée sélectionnée :",
                                        textFromValue(value))
                        }
                        Component.onCompleted: {
                            value = 90
                        }
                    }

                    // Pousse le bouton vers la droite
                    Item {
                        Layout.fillWidth: true
                    }

                    MyButton {
                        id: btnPlanifier
                        text: "Planifier"
                        enabled: false
                        onClicked: {
                            if (wModules.currentIndex !== -1) {
                                let idModule = wModules.model.getId(
                                        wModules.currentIndex)
                                let idCourseType = courseTypeCombo.model.getId(
                                        courseTypeCombo.currentIndex)

                                let date = dateField.text // format: "dd/MM/yyyy"

                                let h = Math.floor(timeSpin.value / 60)
                                let m = timeSpin.value % 60
                                let heureDebut = Qt.formatTime(new Date(0, 0, 0, h,
                                                                        m), "hh:mm")

                                let duree = dureeSpin.value
                                let weeks = chkRepeat.checked ? repeatWeeks.value : 1
                                let conflicts = sessionPlanner.findConflicts(idModule, date,
                                                                             heureDebut, duree, weeks)
                                checkConflicts(conflicts, () => {
                                    let sessionId = sessionPlanner.addSession(idModule,
                                                                              idCourseType, date,
                                                                              heureDebut, duree, weeks)
                                    listeSeances.model.loadSessions()
                                    if (sessionId >= 0) {
                                        selectSession(sessionId)
                                        console.log("Planification réussie...")
                                    } else {
                                        deselectSession()
                                        databaseManager.reportError("La séance n'a pas pu être planifiée.")
                                    }
                                })
                            }
                        }
                    }
                }

                // Répéter la séance chaque semaine (ligne à part : la ligne précédente est déjà pleine)
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    CheckBox {
                        id: chkRepeat
                        text: "Répéter chaque semaine"
                    }

                    MySpinBox {
                        id: repeatWeeks
                        Layout.preferredWidth: 120
                        enabled: chkRepeat.checked
                        from: 2
                        to: 20
                        value: 14
                        textFromValue: function (value, locale) {
                            return value + " sem."
                        }
                        valueFromText: function (text, locale) {
                            return parseInt(text)
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                    }
                }
            }
        }

        // Liste des séances et marquage des absences
        MyGroupBox {
            id: lSessions
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 220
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
                        }
                    }

                    MyButton {
                        id: btnEditer
                        text: "Éditer"
                        enabled: listeSeances.currentIndex !== -1
                        Layout.preferredHeight: listeSeances.height
                        topInset: 0
                        bottomInset: 0
                        onClicked: {
                            editSessionDialog.load()
                            editSessionDialog.open()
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
                            confirmDeleteSession.open()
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

                // Recherche et marquage groupé
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    MyTextField {
                        id: searchAbsences
                        Layout.fillWidth: true
                        placeholderText: "Rechercher (nom, prénom, n° d'inscription)"
                    }

                    MyButton {
                        id: btnTousPresents
                        text: "Tous présents"
                        enabled: listeSeances.currentIndex !== -1
                        ToolTip.visible: hovered
                        ToolTip.text: "Marquer présents les étudiants non encore marqués"
                        onClicked: {
                            absenceModel.markUnmarked(welcomeInterface.presentPresenceId)
                        }
                    }
                }

                // Tableau des absences (en-tête + lignes)
                ColumnLayout {
                    id: myColumnAbsences
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 1
                    // Largeurs des colonnes, espacement entre colonnes déduit
                    readonly property int columnSpacing: 2
                    property var columnWidths: {
                        let w = myColumnAbsences.width - 3 * columnSpacing
                        return [w * .15, w * .2, w * .2, w * .45]
                    }

                    Row {
                        id: header
                        Layout.fillWidth: true
                        height: 36
                        spacing: myColumnAbsences.columnSpacing
                        Repeater {
                            model: ["N˚ inscription", "Nom", "Prénom", "Présence"]
                            Rectangle {
                                width: myColumnAbsences.columnWidths[index]
                                height: parent.height
                                color: "#0078d4"
                                border.color: "#d0d0d0"
                                border.width: 1
                                Text {
                                    anchors.centerIn: parent
                                    text: modelData
                                    font.pixelSize: 14
                                    font.bold: true
                                    color: "#ffffff"
                                }
                            }
                        }
                    }

                    MyTableView {
                        id: tableAbsences
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        leftMargin: 0
                        rightMargin: 0
                        columnSpacing: myColumnAbsences.columnSpacing
                        rowSpacing: 1
                        model: absenceProxy

                        delegate: Rectangle {
                            id: absenceCell
                            implicitHeight: 34
                            implicitWidth: -1
                            border.color: "#d0d0d0"
                            border.width: 1
                            required property int row
                            property int presenceId: model.presence
                            // Étudiants restant à marquer
                            color: presenceId === welcomeInterface.unmarkedPresenceId ? "#fff8e1" : "white"
                            Item {
                                anchors.fill: parent
                                Loader {
                                    anchors.fill: parent
                                    sourceComponent: column === 3 ? componentPresence : textItem
                                }

                                Component {
                                    id: textItem
                                    Text {
                                        anchors.centerIn: parent
                                        font.pixelSize: 14
                                        text: {
                                            switch (column) {
                                            case 0:
                                                return model.inscri
                                            case 1:
                                                return model.nom
                                            case 2:
                                                return model.prenom
                                            default:
                                                return ""
                                            }
                                        }
                                    }
                                }

                                // Pastilles de présence : un clic marque, un second clic efface
                                Component {
                                    id: componentPresence
                                    Row {
                                        id: pills
                                        anchors.fill: parent
                                        anchors.margins: 3
                                        spacing: 3
                                        Repeater {
                                            id: pillRepeater
                                            model: presenceModel
                                            delegate: Rectangle {
                                                // L'état "non marqué" n'a pas de pastille
                                                visible: model.id !== welcomeInterface.unmarkedPresenceId
                                                readonly property bool active: absenceCell.presenceId === model.id
                                                readonly property color pillColor: welcomeInterface.presenceColors[model.id] || "#757575"
                                                // Nombre de pastilles affichées (sans l'état "non marqué")
                                                readonly property int pillCount: Math.max(1, pillRepeater.count - 1)
                                                width: (pills.width - pills.spacing * (pillCount - 1)) / pillCount
                                                height: pills.height
                                                radius: height / 2
                                                color: active ? pillColor : "white"
                                                border.color: pillColor
                                                border.width: 1
                                                Text {
                                                    anchors.centerIn: parent
                                                    text: model.label
                                                    font.pixelSize: 12
                                                    font.bold: parent.active
                                                    color: parent.active ? "white" : parent.pillColor
                                                }
                                                MouseArea {
                                                    anchors.fill: parent
                                                    cursorShape: Qt.PointingHandCursor
                                                    onClicked: {
                                                        let newId = parent.active ? welcomeInterface.unmarkedPresenceId : model.id
                                                        absenceModel.setPresence(absenceProxy.sourceRow(absenceCell.row), newId)
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
