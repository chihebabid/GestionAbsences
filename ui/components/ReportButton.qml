import QtQuick
import com.enhancetech.absences

// Lien « Fiche » à droite d'une cellule : ouvre la fiche de l'étudiant de la ligne
Rectangle {
    id: control
    signal clicked()
    anchors.right: parent ? parent.right : undefined
    anchors.verticalCenter: parent ? parent.verticalCenter : undefined
    anchors.rightMargin: 4
    width: label.implicitWidth + 12
    height: 22
    radius: 4
    color: reportMouse.containsMouse ? Theme.accentFill : Theme.surface
    border.color: Theme.accent
    Text {
        id: label
        anchors.centerIn: parent
        text: "Fiche"
        font.pixelSize: 12
        color: reportMouse.containsMouse ? Theme.accentText : Theme.accent
    }
    MouseArea {
        id: reportMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: control.clicked()
    }
}
