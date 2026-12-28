import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences
import "qrc:/qml/."

// Appel de la séance sélectionnée : recherche, compteurs et liste des étudiants, à la souris ou au clavier
ColumnLayout {
    id: control
    spacing: 8
    property bool sessionSelected: false
    // Présences modifiées ; appel réinitialisé
    signal presenceChanged()
    signal callReset()

    function startRollCall() {
        tableAbsences.startRollCall()
    }

    // Nouvelle séance affichée
    function resetPosition() {
        tableAbsences.currentRollRow = 0
    }

    // Lettre de chaque état pour l'appel au clavier
    readonly property var presenceKeys: ({
        [Qt.Key_P]: 2,  // Présent
        [Qt.Key_A]: 3,  // Absent
        [Qt.Key_R]: 4,  // Retard
        [Qt.Key_J]: 5   // Justifié
    })

    // Couleur de chaque état de présence (identifiants de la table presence)
    readonly property var presenceColors: ({
        2: Theme.present,   // Présent
        3: Theme.danger,   // Absent
        4: Theme.warning,   // Retard
        5: Theme.excused    // Justifié
    })
    readonly property int unmarkedPresenceId: 1
    readonly property int presentPresenceId: 2

    // Marquer un étudiant (row : ligne affichée) ; faux et message d'erreur en cas d'échec
    function setPresence(row, presenceId) {
        if (absenceModel.setPresence(absenceProxy.sourceRow(row), presenceId)) {
            presenceChanged()
            return true
        }
        databaseManager.reportError("La présence n'a pas pu être enregistrée.")
        return false
    }

    // Recherche dans la liste des étudiants de la séance
    StudentFilterProxyModel {
        id: absenceProxy
        sourceModel: absenceModel
        searchRoles: ["inscri", "nom", "prenom"]
        filterText: searchAbsences.text
    }

    MyMessageDialog {
        id: confirmReset
        acceptText: "Réinitialiser"
        title: "Réinitialiser l'appel"
        text: "Effacer l'appel de cette séance ?"
        informativeText: "Tous les étudiants redeviendront « non marqués »."
        onAccepted: {
            if (!absenceModel.resetPresences())
                databaseManager.reportError("L'appel n'a pas pu être réinitialisé.")
            control.callReset()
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
            onTextChanged: tableAbsences.currentRollRow = 0
            // Entrée ou ↓ : continuer l'appel au clavier dans la liste
            onAccepted: tableAbsences.startRollCall()
            Keys.onDownPressed: tableAbsences.startRollCall()
        }

        MyButton {
            id: btnTousPresents
            text: "Tous présents"
            enabled: control.sessionSelected
            ToolTip.visible: hovered
            ToolTip.text: "Marquer présents les étudiants non encore marqués"
            onClicked: {
                if (absenceModel.markUnmarked(control.presentPresenceId) > 0)
                    control.presenceChanged()
                tableAbsences.forceActiveFocus()
            }
        }

        MyButton {
            id: btnReset
            text: "Réinitialiser l'appel"
            enabled: control.sessionSelected
                     && absenceModel.presentCount + absenceModel.absentCount
                        + absenceModel.lateCount + absenceModel.excusedCount > 0
            onClicked: confirmReset.open()
        }
    }

    // Résumé de l'appel en direct et rappel des raccourcis
    RowLayout {
        Layout.fillWidth: true
        visible: control.sessionSelected
        spacing: 14
        Repeater {
            model: [
                { "count": absenceModel.presentCount, "one": "présent", "many": "présents", "color": control.presenceColors[2] },
                { "count": absenceModel.absentCount, "one": "absent", "many": "absents", "color": control.presenceColors[3] },
                { "count": absenceModel.lateCount, "one": "retard", "many": "retards", "color": control.presenceColors[4] },
                { "count": absenceModel.excusedCount, "one": "justifié", "many": "justifiés", "color": control.presenceColors[5] },
                { "count": absenceModel.unmarkedCount, "one": "non marqué", "many": "non marqués", "color": Theme.textFaint }
            ]
            Text {
                text: modelData.count + " " + (modelData.count > 1 ? modelData.many : modelData.one)
                font.pixelSize: 14
                font.bold: true
                color: modelData.color
            }
        }
        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignRight
            elide: Text.ElideRight
            text: "Clavier : P présent, A absent, R retard, J justifié, ↑ ↓"
            font.pixelSize: 12
            color: tableAbsences.activeFocus ? Theme.accent : Theme.textFaint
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
            id: tableAbsences
            Layout.fillWidth: true
            Layout.fillHeight: true
            leftMargin: 0
            rightMargin: 0
            columnSpacing: myColumnAbsences.columnSpacing
            rowSpacing: 1
            model: absenceProxy
            // Flèches gérées ici (ligne de l'appel), et non par la sélection de TableView
            keyNavigationEnabled: false

            // Étudiant courant de l'appel au clavier
            property int currentRollRow: 0

            function startRollCall() {
                forceActiveFocus()
                moveTo(currentRollRow)
            }

            function moveTo(row) {
                if (rows <= 0)
                    return
                currentRollRow = Math.max(0, Math.min(row, rows - 1))
                positionViewAtRow(currentRollRow, TableView.Contain)
            }

            Keys.onPressed: event => {
                // Raccourcis de l'application (Ctrl, Alt) laissés de côté
                if (rows <= 0 || (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)))
                    return
                if (event.key === Qt.Key_Down) {
                    moveTo(currentRollRow + 1)
                } else if (event.key === Qt.Key_Up) {
                    moveTo(currentRollRow - 1)
                } else if (control.presenceKeys[event.key] !== undefined) {
                    // Touche maintenue : ne pas marquer toute la liste
                    if (!event.isAutoRepeat
                            && control.setPresence(currentRollRow,
                                                        control.presenceKeys[event.key]))
                        moveTo(currentRollRow + 1)
                } else {
                    return
                }
                event.accepted = true
            }

            delegate: Rectangle {
                id: absenceCell
                implicitHeight: 34
                implicitWidth: -1
                readonly property bool isCurrent: tableAbsences.activeFocus && row === tableAbsences.currentRollRow
                border.color: isCurrent ? Theme.accent : Theme.border
                border.width: isCurrent ? 2 : 1
                required property int row
                property int presenceId: model.presence
                // Étudiant courant de l'appel au clavier, étudiants restant à marquer
                color: isCurrent ? Theme.current : presenceId === control.unmarkedPresenceId ? Theme.warningSurface : Theme.surface
                // Un clic sur la ligne en fait la ligne courante
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        tableAbsences.currentRollRow = absenceCell.row
                        tableAbsences.forceActiveFocus()
                    }
                }
                Item {
                    anchors.fill: parent
                    Loader {
                        anchors.fill: parent
                        sourceComponent: column === 3 ? componentPresence : textItem
                    }

                    Component {
                        id: textItem
                        Text {
                            color: Theme.text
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
                                    visible: model.id !== control.unmarkedPresenceId
                                    readonly property bool active: absenceCell.presenceId === model.id
                                    readonly property color pillColor: control.presenceColors[model.id] || Theme.textFaint
                                    // Nombre de pastilles affichées (sans l'état "non marqué")
                                    readonly property int pillCount: Math.max(1, pillRepeater.count - 1)
                                    width: (pills.width - pills.spacing * (pillCount - 1)) / pillCount
                                    height: pills.height
                                    radius: height / 2
                                    color: active ? pillColor : Theme.surface
                                    border.color: pillColor
                                    border.width: 1
                                    Text {
                                        anchors.centerIn: parent
                                        text: model.label
                                        font.pixelSize: 12
                                        font.bold: parent.active
                                        color: parent.active ? Theme.statusText : parent.pillColor
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            let newId = parent.active ? control.unmarkedPresenceId : model.id
                                            control.setPresence(absenceCell.row, newId)
                                            tableAbsences.currentRollRow = absenceCell.row
                                            tableAbsences.forceActiveFocus()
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
