import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences
import "qrc:/qml/."

// Détail des alertes ; un clic ouvre l'appel de la séance ou la fiche de l'étudiant
MyDialog {
    id: control
    property var missingSessions: []
    property var criticalStudents: []
    signal sessionActivated(var session)
    signal studentActivated(int studentId, int semestre)
    title: "Alertes"
    cancelable: false
    acceptText: "Fermer"
    width: Math.min((Overlay.overlay ? Overlay.overlay.width : 800) - 40, 700)
    height: Math.min((Overlay.overlay ? Overlay.overlay.height : 600) - 40, 560)

    function show(tab) {
        alertTabs.currentIndex = tab
        open()
    }

    ColumnLayout {
        anchors.fill: parent
        TabBar {
            id: alertTabs
            Layout.fillWidth: true
            TabButton { text: "Appels à faire (" + control.missingSessions.length + ")" }
            TabButton { text: "Seuil critique (" + control.criticalStudents.length + ")" }
        }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 2
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            model: alertTabs.currentIndex === 0 ? control.missingSessions : control.criticalStudents
            delegate: ItemDelegate {
                readonly property bool isSession: modelData.state !== undefined
                width: ListView.view.width
                height: 34
                text: isSession
                      ? modelData.date.split("-").reverse().join("/") + "  " + modelData.start + "  " + modelData.section
                        + " - " + modelData.module + " (" + modelData.type + ")"
                      : modelData.student + "  (" + modelData.section + ") - " + modelData.module + " : "
                        + modelData.rate.toFixed(1) + " %" + (modelData.recent ? "  - nouveau" : "")
                contentItem: Text {
                    text: parent.text
                    elide: Text.ElideRight
                    verticalAlignment: Text.AlignVCenter
                    font.pixelSize: 14
                    font.bold: !parent.isSession && modelData.recent
                    color: parent.isSession ? Theme.accent : Theme.danger
                }
                onClicked: {
                    // Fiche de l'étudiant par-dessus les alertes, pour en consulter plusieurs
                    if (!isSession) {
                        control.studentActivated(modelData.studentId, modelData.semestre)
                        return
                    }
                    control.close()
                    control.sessionActivated(modelData)
                }
            }
        }
    }
}
