import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences
import "qrc:/qml/."
import "../components"

// Reprogrammer une séance, les suivantes ou toute sa série
MyDialog {
    id: control
    title: "Reprogrammer la séance"
    acceptText: "Enregistrer"

    required property SessionPlanner sessionPlanner
    property int sessionId: -1
    // request : {sessionId, date (jj/mm/aaaa), start (hh:mm), duration, wholeSeries, followingOnly}
    signal rescheduleRequested(var request)

    // info : voir SessionModel.sessionInfo()
    function show(id, info) {
        sessionId = id
        editDate.text = info.date
        let parts = info.start.split(":")
        editStart.value = parseInt(parts[0]) * 60 + parseInt(parts[1])
        editDuration.value = info.duration
        editScope.load(id)
        open()
    }

    PopupDate {
        id: editCalendarPopup
        onDateSelected: text => editDate.text = text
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
            MouseArea {
                anchors.fill: parent
                onClicked: editCalendarPopup.openAt(editDate.text)
            }
        }
        MyText { text: "Heure début :" }
        TimeSpinBox {
            id: editStart
            Layout.preferredWidth: 140
            from: 8 * 60
            to: 18 * 60
        }
        MyText { text: "Durée :" }
        TimeSpinBox {
            id: editDuration
            Layout.preferredWidth: 140
            from: 15
            to: 3 * 60
        }
        MyText {
            text: "Appliquer à :"
            visible: editScope.visible
        }
        SessionScopeCombo {
            id: editScope
            sessionPlanner: control.sessionPlanner
            Layout.preferredWidth: 300
        }
        Text {
            Layout.columnSpan: 2
            Layout.preferredWidth: 400
            visible: editScope.wholeSeries
            wrapMode: Text.WordWrap
            font.pixelSize: 12
            color: editScope.markedCount > 0 ? Theme.danger : Theme.textMuted
            text: "Chaque séance est décalée du même nombre de jours et prend cet horaire."
                  + (editScope.markedCount > 0 ? " Attention : l'appel de " + editScope.markedCount
                                                 + " d'entre elles est déjà fait, leur date changera aussi." : "")
        }
    }

    onAccepted: rescheduleRequested({
        "sessionId": sessionId,
        "date": editDate.text,
        "start": editStart.timeText,
        "duration": editDuration.value,
        "wholeSeries": editScope.wholeSeries,
        "followingOnly": editScope.followingOnly
    })
}
