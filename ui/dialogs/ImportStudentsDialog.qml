import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences
import "qrc:/qml/."

// Aperçu d'un fichier CSV d'étudiants : rien n'est enregistré avant la validation
MyDialog {
    id: control
    title: "Importer des étudiants"
    acceptText: "Importer (" + validCount + ")"
    acceptEnabled: validCount > 0
    width: Math.min((Overlay.overlay ? Overlay.overlay.width : 800) - 40, 860)
    height: Math.min((Overlay.overlay ? Overlay.overlay.height : 600) - 40, 600)

    property int sectionId: -1
    property string sectionName: ""
    property var rows: []
    property int validCount: 0
    readonly property int errorCount: rows.length - validCount
    readonly property var shownRows: errorsOnly.checked ? rows.filter(r => r.error !== "") : rows

    // Faux si le fichier n'a pas pu être lu (l'erreur est affichée)
    function show(file, id, name) {
        let result = studentManager.previewCsv(file)
        if (result.error !== "") {
            databaseManager.reportError(result.error)
            return false
        }
        sectionId = id
        sectionName = name
        rows = result.rows
        validCount = result.valid
        errorsOnly.checked = false
        open()
        return true
    }

    onAccepted: studentManager.importPreview(sectionId)

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pixelSize: 14
            color: Theme.text
            text: control.validCount + " étudiant(s) à ajouter à la section " + control.sectionName + "."
        }
        RowLayout {
            Layout.fillWidth: true
            visible: control.errorCount > 0
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                font.pixelSize: 14
                font.bold: true
                color: Theme.danger
                text: "⚠ " + control.errorCount + " ligne(s) en erreur : elles ne seront pas importées."
            }
            CheckBox {
                id: errorsOnly
                text: "Erreurs seulement"
            }
        }

        // Tableau (en-tête + lignes)
        component PreviewRow: Rectangle {
            id: previewRow
            property var values: []
            property bool header: false
            property bool invalid: false
            readonly property var widths: [.06, .13, .16, .15, .2, .3]
            implicitHeight: 28
            color: header ? Theme.accentFill : (invalid ? Theme.dayOffSurface : Theme.surface)
            border.color: Theme.border
            Row {
                anchors.fill: parent
                Repeater {
                    model: previewRow.values
                    Text {
                        width: previewRow.width * previewRow.widths[index]
                        height: previewRow.height
                        leftPadding: 6
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                        font.pixelSize: 13
                        font.bold: previewRow.header
                        text: modelData
                        color: previewRow.header ? Theme.accentText
                                                 : (index === 5 ? Theme.danger : Theme.text)
                        ToolTip.visible: cellHover.hovered && truncated
                        ToolTip.text: text
                        HoverHandler { id: cellHover }
                    }
                }
            }
        }
        PreviewRow {
            Layout.fillWidth: true
            header: true
            values: ["Ligne", "N˚ inscription", "Nom", "Prénom", "E-mail", "Erreur"]
        }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            model: control.shownRows
            delegate: PreviewRow {
                width: ListView.view.width
                invalid: modelData.error !== ""
                values: [modelData.line, modelData.inscri, modelData.nom, modelData.prenom, modelData.mail, modelData.error]
            }
        }
    }
}
