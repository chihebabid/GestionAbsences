import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences
import "qrc:/qml/."
import "../components"

Rectangle {
    id: syntheseInterface
    color: "transparent"

    // Modèle non visuel des modules
    ModuleModel {
        id: moduleModelSynthese
    }

    // Recherche et tri de la synthèse (l'impression garde l'ordre alphabétique)
    StudentFilterProxyModel {
        id: summaryProxy
        sourceModel: summaryTableModel
        searchRoles: ["inscri", "lastName", "firstName"]
        filterText: searchSynthese.text
    }

    // Types de séances propres à cet onglet (le modèle global sert à l'Accueil)
    CourseTypeModel {
        id: courseTypeModelSynthese
        Component.onCompleted: load()
    }

    // Appelé par Main.qml à l'affichage de l'onglet : modules et synthèse à jour
    function refresh() {
        let moduleId = lModulesSynthese.currentIndex >= 0
                ? moduleModelSynthese.getId(lModulesSynthese.currentIndex) : -1
        groupSemestreSynthese.updateListeModule()
        let index = moduleModelSynthese.indexOfId(moduleId)
        lModulesSynthese.currentIndex = index >= 0 ? index : (lModulesSynthese.count > 0 ? 0 : -1)
        groupSemestreSynthese.updateListeSeance()
    }

    // Courriel d'avertissement aux étudiants dépassant le seuil (destinataires en copie cachée)
    function warnByMail(threshold) {
        let mails = summaryTableModel.mailsAbove(threshold)
        if (mails.length === 0) {
            databaseManager.reportError("Aucun étudiant (avec une adresse e-mail) ne dépasse " + threshold + " % d'absences.")
            return
        }
        let subject = "Avertissement : absences en " + summaryTableModel.moduleName()
        let body = "Bonjour,\n\nVotre taux d'absences non justifiées dans le module "
                + summaryTableModel.moduleName() + " dépasse " + threshold + " %.\n"
                + "Nous vous rappelons que l'assiduité est obligatoire.\n\nCordialement,"
        Qt.openUrlExternally("mailto:?bcc=" + encodeURIComponent(mails.join(","))
                             + "&subject=" + encodeURIComponent(subject)
                             + "&body=" + encodeURIComponent(body))
    }

    // Détail des absences d'un étudiant, avec justification
    MyDialog {
        id: detailDialog
        title: "Absences de " + studentName
        // Dimensions selon la fenêtre (la page peut être de taille nulle si elle est masquée)
        width: Math.min((Overlay.overlay ? Overlay.overlay.width : 800) - 40, 760)
        height: Math.min((Overlay.overlay ? Overlay.overlay.height : 600) - 40, 640)
        cancelable: false
        acceptText: "Fermer"
        property int sourceRow: -1
        property string studentName: ""
        // Répartition des séances par état : [{presenceId, label, count}]
        property var stats: []
        readonly property int statsTotal: stats.reduce((total, s) => total + s.count, 0)
        // Mêmes couleurs que les pastilles de l'Accueil ; gris pour "non marqué"
        readonly property var presenceColors: ({
            1: "#9e9e9e",   // Non marqué
            2: "#2e7d32",   // Présent
            3: "#c62828",   // Absent
            4: "#ef6c00",   // Retard
            5: "#1565c0"    // Justifié
        })

        function show(row, name) {
            sourceRow = row
            studentName = name
            reloadDetails()
            open()
        }

        // Liste et camembert à jour (ex. après justification d'une absence)
        function reloadDetails() {
            detailList.model = summaryTableModel.absenceDetails(sourceRow)
            stats = summaryTableModel.presenceStats(sourceRow)
        }


        ColumnLayout {
            anchors.fill: parent
            spacing: 6

            // Camembert : répartition des séances passées de l'étudiant
            MyPieChart {
                Layout.fillWidth: true
                title: detailDialog.statsTotal + " séance(s) passée(s)"
                emptyText: "Aucune séance passée pour les types sélectionnés"
                slices: detailDialog.stats.map(s => ({
                    "label": s.label,
                    "value": s.count,
                    "color": detailDialog.presenceColors[s.presenceId] || "#757575"
                }))
            }

            Text {
                visible: detailList.count === 0
                text: "Aucune absence ni aucun retard pour les types de séances sélectionnés."
                color: "#555555"
            }

            ListView {
                id: detailList
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 4
                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                }
                delegate: Rectangle {
                    width: ListView.view.width
                    height: 44
                    border.color: "#d0d0d0"
                    radius: 4
                    required property var modelData
                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 6
                        spacing: 8
                        Text {
                            Layout.preferredWidth: 190
                            text: modelData.date + "  " + modelData.start + " - " + modelData.end + "  (" + modelData.type + ")"
                        }
                        Text {
                            Layout.preferredWidth: 70
                            text: modelData.presence
                            font.bold: true
                            color: modelData.presenceId === 3 ? "#c62828"
                                 : modelData.presenceId === 4 ? "#ef6c00" : "#1565c0"
                        }
                        // Absent <-> Justifié (sans effet sur un retard)
                        CheckBox {
                            text: "Justifiée"
                            // Masquée sans libérer sa place : colonnes alignées d'une ligne à l'autre
                            opacity: modelData.presenceId !== 4 ? 1 : 0
                            enabled: modelData.presenceId !== 4
                            checked: modelData.presenceId === 5
                            onToggled: {
                                if (summaryTableModel.setAbsenceJustified(modelData.absenceId, checked))
                                    detailDialog.reloadDetails()
                            }
                        }
                        MyTextField {
                            Layout.fillWidth: true
                            topPadding: 6
                            bottomPadding: 6
                            // Pas d'étiquette flottante (ligne compacte) : indication seulement si le champ est vide
                            placeholderText: text === "" && !activeFocus ? "Justification (ex. certificat médical)" : ""
                            text: modelData.note
                            onEditingFinished: {
                                if (text !== modelData.note)
                                    summaryTableModel.setAbsenceNote(modelData.absenceId, text)
                            }
                        }
                    }
                }
            }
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
            text: "Année universitaire : " + databaseManager.educationYear[0]+" - "+databaseManager.educationYear[1]
            font.pixelSize: 18
        }

        // Sélection du semestre, de la section, du module et des types de séances
        MyGroupBox {
            id: groupSemestreSynthese
            Layout.fillWidth: true
            title: qsTr("Sélectionner le module")

            function updateListeModule() {
                if (semestreComboSynthese.currentIndex >= 0
                        && lSectionsSynthese.currentIndex >= 0) {
                    let sectionIndex = lSectionsSynthese.currentIndex
                    let sectionId = lSectionsSynthese.model.getSectionId(
                            sectionIndex)
                    let semestre = semestreComboSynthese.model[semestreComboSynthese.currentIndex]
                    lModulesSynthese.model.loadModulesForSection(sectionId,
                                                                 semestre)
                } else {
                    // Aucune section (ex. toutes supprimées) : plus de modules ni de synthèse
                    lModulesSynthese.model.loadModulesForSection(-1, -1)
                    updateListeSeance()
                }
            }

            function sendTypesCours(moduleId) {
                Qt.callLater(() => {
                                 const selectedTypeIds = []
                                 for (var i = 0; i < layoutCheckBoxes.children.length; ++i) {
                                     let cb = layoutCheckBoxes.children[i]
                                     if (cb.enabled && cb.checked) {
                                         selectedTypeIds.push(cb.typeId)
                                     }
                                 }
                                 summaryTableModel.loadAbsencesListForModule(
                                     moduleId, selectedTypeIds)
                             })
            }

            function updateListeSeance() {
                if (lModulesSynthese.currentIndex >= 0
                        && semestreComboSynthese.currentIndex >= 0
                        && lSectionsSynthese.currentIndex >= 0) {
                    console.log("Semestre " + semestreComboSynthese.currentIndex
                                + " section: " + lSectionsSynthese.currentIndex
                                + " module: " + lModulesSynthese.currentIndex)
                    let moduleId = lModulesSynthese.model.getId(
                            lModulesSynthese.currentIndex)
                    courseTypeModelSynthese.loadCourseTypesForModule(moduleId)
                    sendTypesCours(moduleId)
                } else {
                    // Aucun module (section ou semestre sans module) : vider la synthèse
                    courseTypeModelSynthese.loadCourseTypesForModule(-1)
                    summaryTableModel.loadAbsencesListForModule(-1, [])
                }
            }

            ColumnLayout {
                width: parent.width
                spacing: 8

                // Semestre, section et module
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    MyText {
                        text: "Semestre :"
                    }

                    MyComboBox {
                        id: semestreComboSynthese
                        Layout.preferredWidth: 100
                        model: [1, 2]
                        onCurrentIndexChanged: {
                            groupSemestreSynthese.updateListeModule()
                            groupSemestreSynthese.updateListeSeance()
                        }
                    }

                    MyText {
                        text: "Section :"
                    }

                    MyComboBox {
                        id: lSectionsSynthese
                        selectFirst: true
                        Layout.fillWidth: true
                        Layout.horizontalStretchFactor: 1
                        textRole: "name"
                        model: sectionModel
                        onCurrentIndexChanged: {
                            groupSemestreSynthese.updateListeModule()
                            Qt.callLater(() => {
                                             if (lModulesSynthese.count > 0)
                                                 lModulesSynthese.currentIndex = 0 // facultatif
                                             // Section sans module : synthèse vidée
                                             groupSemestreSynthese.updateListeSeance()
                                         })
                        }
                    }

                    MyText {
                        text: "Module :"
                    }

                    MyComboBox {
                        id: lModulesSynthese
                        selectFirst: true
                        Layout.fillWidth: true
                        Layout.horizontalStretchFactor: 2
                        textRole: "name"
                        model: moduleModelSynthese
                        onCurrentIndexChanged: {
                            groupSemestreSynthese.updateListeSeance()
                        }
                    }
                }

                // Types de séances pris en compte dans la synthèse
                RowLayout {
                    id: groupTypesSeances
                    Layout.fillWidth: true
                    spacing: 8

                    MyText {
                        text: "Types de séances :"
                    }

                    Flow {
                        id: layoutCheckBoxes
                        Layout.fillWidth: true
                        spacing: 8

                        Repeater {
                            model: courseTypeModelSynthese
                            delegate: CheckBox {
                                text: model.name
                                property int typeId: model.id
                                enabled: model.hasSessions
                                checked: model.hasSessions
                                onCheckedChanged: {
                                    console.log("Type selected:", text, "ID:", typeId, "State:", checked)
                                    // Aucun module sélectionné : rien à recalculer
                                    if (lModulesSynthese.currentIndex < 0)
                                        return
                                    let moduleId = lModulesSynthese.model.getId(
                                            lModulesSynthese.currentIndex)
                                    groupSemestreSynthese.sendTypesCours(moduleId)
                                }
                            }
                        }
                    }
                }
            }
        }

        // Synthèse des absences
        MyGroupBox {
            id: groupSynthese
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 220
            title: qsTr("Synthèse")

            ColumnLayout {
                anchors.fill: parent
                spacing: 8

                // Nombre de séances, légende des couleurs et impression
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    MyText {
                        id: textNbSessions
                        leftPadding: 0
                        font.pixelSize: 16
                        font.bold: true
                        text: summaryTableModel ? qsTr("Nombre de séances : ")
                                                   + summaryTableModel.nbSessions + " / "
                                                   + summaryTableModel.nbTotalSessions : ""
                        ToolTip.visible: nbSessionsHover.hovered
                        ToolTip.text: "Séances effectuées (passées et pointées) / séances planifiées"
                        HoverHandler { id: nbSessionsHover }
                    }

                    // Séances passées sans appel : non comptées, à pointer depuis l'Accueil
                    Text {
                        visible: summaryTableModel.nbUnmarkedSessions > 0
                        text: "⚠ " + summaryTableModel.nbUnmarkedSessions + " séance(s) passée(s) non pointée(s)"
                        color: "#ef6c00"
                        font.pixelSize: 14
                        font.bold: true
                    }

                    MyTextField {
                        id: searchSynthese
                        Layout.fillWidth: true
                        placeholderText: "Rechercher (nom, prénom, n° d'inscription)"
                        ToolTip.visible: hovered
                        ToolTip.text: "Double-cliquez sur un étudiant pour voir le détail de ses absences et les justifier"
                    }

                    // Légende : mêmes seuils que les couleurs des lignes du tableau
                    Repeater {
                        model: [{ couleur: "#d0f5d0", libelle: "≤ 15 %" },
                                { couleur: "#ffe5b4", libelle: "≤ 30 %" },
                                { couleur: "#f8e0e0", libelle: "> 30 %" }]
                        Row {
                            spacing: 4
                            Rectangle {
                                width: 14
                                height: 14
                                anchors.verticalCenter: parent.verticalCenter
                                color: modelData.couleur
                                border.color: "#d0d0d0"
                                border.width: 1
                            }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.libelle
                                font.pixelSize: 12
                                color: "#555555"
                            }
                        }
                    }

                    // Avertir par e-mail les étudiants au-delà d'un seuil
                    MyButton {
                        id: btnMails
                        text: "E-mails…"
                        enabled: summaryTableModel.nbSessions > 0
                        onClicked: mailMenu.popup()
                        Menu {
                            id: mailMenu
                            MenuItem {
                                text: "Copier les e-mails (> 15 %)"
                                onTriggered: summaryTableModel.copyMailsAbove(15)
                            }
                            MenuItem {
                                text: "Copier les e-mails (> 30 %)"
                                onTriggered: summaryTableModel.copyMailsAbove(30)
                            }
                            MenuSeparator {}
                            MenuItem {
                                text: "Avertissement par e-mail (> 15 %)"
                                onTriggered: syntheseInterface.warnByMail(15)
                            }
                            MenuItem {
                                text: "Avertissement par e-mail (> 30 %)"
                                onTriggered: syntheseInterface.warnByMail(30)
                            }
                        }
                    }

                    MyButton {
                        id: btnExporterCsv
                        text: "Exporter CSV"
                        enabled: lModulesSynthese.currentIndex >= 0
                        onClicked: printerManage.startPrinting("csv")
                    }

                    MyButton {
                        id: btnImprimerSynthese
                        text: "Imprimer"
                        enabled: lModulesSynthese.currentIndex >= 0
                        onClicked: {
                            printerManage.startPrinting("synthese")
                        }
                    }
                }

                // Tableau de synthèse (en-tête + lignes)
                ColumnLayout {
                    id: myColumnSynthese
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 1
                    // Largeurs des colonnes, espacement entre colonnes déduit
                    readonly property int columnSpacing: 2
                    property var columnWidths: {
                        let w = myColumnSynthese.width - 4 * columnSpacing
                        return [w * .15, w * .2, w * .2, w * .225, w * .225]
                    }
                    function columnWidth(col) {
                        return columnWidths[col]
                    }

                    Row {
                        id: headerSynthese
                        Layout.fillWidth: true
                        spacing: myColumnSynthese.columnSpacing
                        height: 36

                        // Clic sur un en-tête : trier (les colonnes numériques commencent par le plus grand)
                        Repeater {
                            model: ["N˚ inscription", "Nom", "Prénom", "Nombre d'absences", "Pourcentage"]
                            Rectangle {
                                width: myColumnSynthese.columnWidth(index)
                                height: parent.height
                                color: headerMouse.containsMouse ? "#106ebe" : "#0078d4"
                                border.color: "#d0d0d0"
                                border.width: 1

                                Text {
                                    anchors.centerIn: parent
                                    text: modelData + (summaryProxy.sortedColumn === index
                                                       ? (summaryProxy.descending ? " ▼" : " ▲") : "")
                                    font.pixelSize: 14
                                    font.bold: true
                                    color: "#ffffff"
                                }

                                MouseArea {
                                    id: headerMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: summaryProxy.toggleSort(index, index >= 3)
                                }
                            }
                        }
                    }

                    // Tableau
                    TableView {
                        id: tableAbsencesSynthese
                        interactive: true
                        boundsBehavior: Flickable.StopAtBounds
                        flickableDirection: Flickable.AutoFlickIfNeeded
                        pressDelay: 999999
                        leftMargin: 0
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        columnSpacing: myColumnSynthese.columnSpacing
                        rowSpacing: 1
                        clip: true
                        model: summaryProxy
                        z: 2
                        ScrollBar.vertical: ScrollBar {
                            policy: ScrollBar.AsNeeded
                        }

                        columnWidthProvider: function (col) {
                            return myColumnSynthese.columnWidth(col);
                        }

                        // pressDelay retient les appuis : onDoubleClicked n'arrive jamais aux cellules.
                        // Le double-clic est donc reconstitué à partir de deux clics rapprochés sur la même ligne.
                        property int lastClickedRow: -1
                        property double lastClickTime: 0
                        function rowClicked(proxyRow) {
                            let now = Date.now()
                            if (proxyRow === lastClickedRow
                                    && now - lastClickTime <= Qt.styleHints.mouseDoubleClickInterval) {
                                lastClickedRow = -1
                                let sourceRow = summaryProxy.sourceRow(proxyRow)
                                let name = summaryProxy.data(summaryProxy.index(proxyRow, 1)) + " "
                                         + summaryProxy.data(summaryProxy.index(proxyRow, 2))
                                detailDialog.show(sourceRow, name)
                            } else {
                                lastClickedRow = proxyRow
                                lastClickTime = now
                            }
                        }

                        delegate: Rectangle {
                            implicitHeight: 30
                            border.color: "#d0d0d0"
                            border.width: 1
                            required property int row
                            property int presenceId: model.presence
                            color: {
                                let p = Number(model.percentage)
                                if (p <= 15)
                                    return "#d0f5d0" // Vert clair
                                else if (p <= 30)
                                    return "#ffe5b4" // Orange clair
                                else
                                    return "#f8e0e0" // Rouge clair
                            }
                            Item {
                                anchors.fill: parent

                                Loader {
                                    anchors.fill: parent
                                    sourceComponent: textItem
                                }

                                // Double-clic : détail des absences de l'étudiant
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: parent.parent.TableView.view.rowClicked(parent.parent.row)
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
                                                return model.lastName
                                            case 2:
                                                return model.firstName
                                            case 3:
                                                // Absences non justifiées (+ justifiées, non comptées)
                                                return model.presence + (model.justified > 0
                                                        ? " (+" + model.justified + " justifiée"
                                                          + (model.justified > 1 ? "s" : "") + ")" : "")
                                            case 4:
                                                return Number(
                                                            model.percentage).toFixed(
                                                            2) + " %"
                                            default:
                                                return ""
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
