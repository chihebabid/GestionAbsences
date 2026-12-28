import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences
import "qrc:/qml/."

// Fiche d'un étudiant : bilan sur tous les modules du semestre et détail des absences
MyDialog {
    id: control
    title: "Fiche étudiant"
    cancelable: false
    acceptText: "Fermer"
    width: Math.min((Overlay.overlay ? Overlay.overlay.width : 800) - 40, 860)
    height: Math.min((Overlay.overlay ? Overlay.overlay.height : 600) - 40, 680)
    property int studentId: -1
    property var info: ({ "modules": [], "details": [], "total": { "rate": 0 } })

    StudentReportModel {
        id: reportModel
    }

    // semestre : 1 ou 2, 0 pour le semestre en cours
    function show(id, semestre) {
        studentId = id
        semestreCombo.currentIndex = (semestre > 0 ? semestre : reportModel.currentSemestre()) - 1
        if (reload())
            open()
    }

    function reload() {
        let report = reportModel.report(studentId, semestreCombo.currentIndex + 1)
        if (report.name === undefined) {
            databaseManager.reportError("Étudiant introuvable.")
            return false
        }
        info = report
        return true
    }

    function rateColor(rate) {
        return rate > preferences.criticalThreshold ? Theme.danger : (rate > preferences.warningThreshold ? Theme.warning : Theme.present)
    }

    // Ligne de tableau : la première cellule est alignée à gauche
    component TableRow: Row {
        id: tableRow
        property var values: []
        property var weights: []
        property bool header: false
        property bool strong: false
        property color lastColor: Theme.text
        height: 28
        Repeater {
            model: tableRow.values
            Rectangle {
                width: tableRow.width * tableRow.weights[index]
                height: tableRow.height
                color: tableRow.header ? Theme.accentFill : (tableRow.strong ? Theme.surfaceAlt : Theme.surface)
                border.color: Theme.border
                Text {
                    anchors.fill: parent
                    leftPadding: 6
                    rightPadding: 6
                    verticalAlignment: Text.AlignVCenter
                    horizontalAlignment: index === 0 ? Text.AlignLeft : Text.AlignHCenter
                    elide: Text.ElideRight
                    font.pixelSize: 13
                    font.bold: tableRow.header || tableRow.strong || index === tableRow.values.length - 1
                    color: tableRow.header ? Theme.accentText : (index === tableRow.values.length - 1 ? tableRow.lastColor : Theme.text)
                    text: modelData
                }
            }
        }
    }

    readonly property var moduleWeights: [.28, .1, .1, .1, .1, .1, .12, .1]
    function tallyValues(t) {
        return [t.label, t.marked, t.present, t.absent, t.excused, t.late, t.hours, t.rate.toFixed(1) + " %"]
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        // Identité, semestre et export
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: control.info.name || ""
                    font.pixelSize: 18
                    font.bold: true
                    color: Theme.accentStrong
                }
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: "N° " + control.info.inscri + "  ·  " + control.info.section + (control.info.mail ? "  ·  " + control.info.mail : "")
                    font.pixelSize: 13
                    color: Theme.textMuted
                }
            }
            MyText { text: "Semestre :" }
            MyComboBox {
                id: semestreCombo
                Layout.preferredWidth: 90
                model: [1, 2]
                onActivated: control.reload()
            }
            MyButton {
                text: "Exporter PDF"
                onClicked: printerManage.exporterFicheEtudiant(control.studentId, semestreCombo.currentIndex + 1,
                                databaseManager.educationYear[0] + " - " + databaseManager.educationYear[1])
            }
        }

        // Bilan par module
        TableRow {
            Layout.fillWidth: true
            header: true
            weights: control.moduleWeights
            values: ["Module", "Séances", "Présent", "Absent", "Justifié", "Retard", "Heures abs.", "Taux"]
        }
        ListView {
            id: moduleList
            Layout.fillWidth: true
            Layout.topMargin: -8
            Layout.preferredHeight: Math.min(contentHeight, 196)
            clip: true
            model: control.info.modules
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            delegate: TableRow {
                width: ListView.view.width
                weights: control.moduleWeights
                values: control.tallyValues(modelData)
                lastColor: control.rateColor(modelData.rate)
            }
        }
        TableRow {
            Layout.fillWidth: true
            Layout.topMargin: -8
            visible: control.info.modules.length > 0
            strong: true
            weights: control.moduleWeights
            values: control.info.total.label ? control.tallyValues(control.info.total) : []
            lastColor: control.rateColor(control.info.total.rate)
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pixelSize: 12
            color: Theme.textMuted
            text: control.info.modules.length === 0 ? "Aucun module pour ce semestre."
                : preferences.rateDefinition + ". Seules les séances dont l'appel a été fait sont comptées."
        }

        // Détail
        Text {
            text: "Absences et retards (" + control.info.details.length + ")"
            font.pixelSize: 14
            font.bold: true
            color: Theme.accentStrong
        }
        ListView {
            id: reportDetails
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: control.info.details
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            delegate: RowLayout {
                width: ListView.view.width - 12
                height: 26
                spacing: 8
                Text {
                    color: Theme.text
                    Layout.preferredWidth: 185
                    font.pixelSize: 13
                    text: modelData.date + "  " + modelData.start + " - " + modelData.end
                }
                Text {
                    color: Theme.text
                    Layout.fillWidth: true
                    Layout.preferredWidth: 200
                    elide: Text.ElideRight
                    font.pixelSize: 13
                    text: modelData.module + " (" + modelData.type + ")"
                }
                Text {
                    Layout.preferredWidth: 60
                    font.pixelSize: 13
                    font.bold: true
                    text: modelData.presence
                    // Mêmes couleurs que l'appel
                    color: modelData.presenceId === 3 ? Theme.danger : (modelData.presenceId === 4 ? Theme.warning : Theme.excused)
                }
                Text {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 160
                    elide: Text.ElideRight
                    font.pixelSize: 13
                    color: Theme.textMuted
                    text: modelData.note
                }
            }
        }
    }
}
