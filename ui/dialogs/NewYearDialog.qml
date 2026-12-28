import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences
import "qrc:/qml/."

// Assistant de nouvelle année universitaire : nouvelle base, avec les sections et modules existants
MyDialog {
    id: control
    title: "Nouvelle année universitaire"
    acceptText: "Créer"
    acceptEnabled: !info.exists
    width: Math.min((Overlay.overlay ? Overlay.overlay.width : 800) - 40, 500)
    property var info: ({})

    function show() {
        // Année suivant celle de la base ouverte, ou année en cours si aucune base n'existe pour elle
        let current = databaseManager.currentEducationYear[0]
        yearSpin.value = databaseManager.newYearInfo(current).exists
                ? Math.max(current, databaseManager.educationYear[0]) + 1 : current
        copySections.checked = true
        copyModules.checked = true
        reload()
        open()
    }

    function reload() {
        info = databaseManager.newYearInfo(yearSpin.value)
    }

    onAccepted: databaseManager.createNewYear(yearSpin.value, copySections.enabled && copySections.checked,
                                              copyModules.enabled && copyModules.checked)

    ColumnLayout {
        anchors.fill: parent
        spacing: 6

        RowLayout {
            MyText {
                leftPadding: 0
                text: "Année universitaire :"
            }
            MySpinBox {
                id: yearSpin
                Layout.preferredWidth: 150
                from: 2000
                to: 2100
                textFromValue: value => value + " - " + (value + 1)
                valueFromText: text => parseInt(text)
                onValueChanged: control.reload()
            }
        }

        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pixelSize: 14
            color: control.info.exists ? Theme.danger : Theme.textMuted
            text: control.info.exists ? "La base de cette année existe déjà : ouvrez-la depuis le menu."
                : (control.info.source ? "Structure reprise de " + control.info.source
                                         + (control.info.sections >= 0 ? " (" + control.info.sections + " section(s), "
                                                                         + control.info.modules + " module(s))" : "")
                                       : "Aucune base à reconduire : la nouvelle base sera vide.")
        }

        CheckBox {
            id: copySections
            text: "Reconduire les sections"
            enabled: !control.info.exists && !!control.info.source
        }
        CheckBox {
            id: copyModules
            text: "Reconduire aussi les modules de chaque section"
            enabled: copySections.enabled && copySections.checked
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pixelSize: 12
            color: Theme.textMuted
            text: "Les étudiants, les séances et les absences ne sont pas repris. La base actuelle n'est pas modifiée."
        }
    }
}
