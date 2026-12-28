import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences
import "qrc:/qml/."
import "../components"

// Suppression d'une séance, des suivantes ou de toute sa série
MyDialog {
    id: control
    acceptText: "Supprimer"
    title: "Supprimer la séance"
    width: Math.min(460, Overlay.overlay ? Overlay.overlay.width - 40 : 460)
    required property SessionPlanner sessionPlanner
    property int sessionId: -1
    signal deleteRequested(int sessionId, bool wholeSeries, bool followingOnly)

    function show(id) {
        sessionId = id
        deleteScope.load(id)
        open()
    }

    onAccepted: deleteRequested(sessionId, deleteScope.wholeSeries, deleteScope.followingOnly)

    ColumnLayout {
        anchors.fill: parent
        spacing: 8
        Text {
            Layout.fillWidth: true
            text: "Supprimer la séance sélectionnée ?"
            wrapMode: Text.WordWrap
            color: Theme.accent
            font.pixelSize: 15
            font.bold: true
        }
        SessionScopeCombo {
            id: deleteScope
            sessionPlanner: control.sessionPlanner
            Layout.fillWidth: true
        }
        Text {
            Layout.fillWidth: true
            text: deleteScope.markedCount > 0
                  ? "⚠ L'appel de " + deleteScope.markedCount + " de ces séances est déjà fait : il sera définitivement perdu."
                  : "Les présences saisies seront également supprimées."
            wrapMode: Text.WordWrap
            color: deleteScope.markedCount > 0 ? Theme.danger : Theme.textMuted
            font.pixelSize: 14
        }
    }
}
