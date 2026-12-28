import QtQuick
import QtQuick.Layouts
import com.enhancetech.absences

// Alertes de l'Accueil : séances à régulariser et étudiants au-dessus du seuil critique
Rectangle {
    id: control
    property int missingCount: 0
    property int criticalCount: 0
    property int recentCount: 0
    // Alerte cliquée : 0 pour les appels à faire, 1 pour le seuil critique
    signal clicked(int tab)
    visible: missingCount > 0 || criticalCount > 0
    implicitHeight: 40
    radius: 5
    color: Theme.warningSurface
    border.color: Theme.warning
    border.width: 2
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 24
        component AlertText: Text {
            signal clicked()
            font.pixelSize: 14
            font.bold: true
            font.underline: alertMouse.containsMouse
            elide: Text.ElideRight
            MouseArea {
                id: alertMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: parent.clicked()
            }
        }
        AlertText {
            visible: control.missingCount > 0
            text: "⚠ " + control.missingCount + (control.missingCount > 1 ? " séances passées sans appel" : " séance passée sans appel")
            color: Theme.warning
            onClicked: control.clicked(0)
        }
        AlertText {
            visible: control.criticalCount > 0
            Layout.fillWidth: true
            // Un étudiant est compté une fois par module concerné
            text: control.criticalCount + " dépassement(s) du seuil critique (" + preferences.criticalThreshold + " %)"
                  + (control.recentCount > 0 ? ", dont " + control.recentCount + " depuis moins d'une semaine" : "")
            color: Theme.danger
            onClicked: control.clicked(1)
        }
        Item {
            Layout.fillWidth: true
            visible: control.criticalCount === 0
        }
    }
}
