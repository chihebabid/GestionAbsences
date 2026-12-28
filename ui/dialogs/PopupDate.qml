import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences
import "qrc:/qml/."

// Choix d'une date ; les jours fériés et les vacances (préférences) sont signalés
Popup {
    id: popup
    width: 320
    height: 380
    modal: true
    focus: true
    anchors.centerIn: Overlay.overlay
    padding: 12

    Overlay.modal: Rectangle { color: Theme.dim }

    // Même style que l'interface principale
    background: Rectangle {
        color: Theme.surface
        radius: 5
        border.color: Theme.accent
        border.width: 2
    }

    // Date choisie, au format dd/MM/yyyy
    signal dateSelected(string text)

    property date selectedDate: new Date()
    property int currentMonth: selectedDate.getMonth()
    property int currentYear: selectedDate.getFullYear()
    // Français de Tunisie : la semaine commence le lundi
    readonly property var calendarLocale: Qt.locale("fr_TN")

    // Ouvrir sur la date text (dd/MM/yyyy), ou aujourd'hui si elle est invalide
    function openAt(text) {
        let parts = /^(\d{2})\/(\d{2})\/(\d{4})$/.exec(text)
        selectedDate = parts ? new Date(parts[3], parts[2] - 1, parts[1]) : new Date()
        currentMonth = selectedDate.getMonth()
        currentYear = selectedDate.getFullYear()
        open()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        // Barre de navigation avec mois et année
        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 10

            MyButton {
                implicitWidth: 40
                implicitHeight: 34
                text: "<"
                onClicked: {
                    if (popup.currentMonth === 0) {
                        popup.currentMonth = 11
                        popup.currentYear--
                    } else {
                        popup.currentMonth--
                    }
                }
            }

            Label {
                text: new Date(popup.currentYear, popup.currentMonth, 1).toLocaleDateString(popup.calendarLocale, "MMMM yyyy")
                font.bold: true
                font.pixelSize: 15
                color: Theme.accent
                Layout.alignment: Qt.AlignHCenter
            }
            MyButton {
                implicitWidth: 40
                implicitHeight: 34
                text: ">"
                onClicked: {
                    if (popup.currentMonth === 11) {
                        popup.currentMonth = 0
                        popup.currentYear++
                    } else {
                        popup.currentMonth++
                    }
                }
            }
        }

        // Affichage des jours de la semaine
        DayOfWeekRow {
            Layout.fillWidth: true
            locale: popup.calendarLocale
        }

        // Grille des jours
        MonthGrid {
            id: grid
            Layout.fillWidth: true
            Layout.fillHeight: true

            month: popup.currentMonth
            year: popup.currentYear
            locale: popup.calendarLocale

            onClicked: (date) => {
                popup.selectedDate = date
                popup.dateSelected(Qt.formatDate(date, "dd/MM/yyyy"))
                popup.close()
            }

            delegate: Rectangle {
                id: dayCell
                width: 40
                height: 40
                radius: 5
                readonly property bool isSelected: model.date.getDate() === popup.selectedDate.getDate()
                       && model.date.getMonth() === popup.selectedDate.getMonth()
                       && model.date.getFullYear() === popup.selectedDate.getFullYear()
                // Vide si le jour est ouvré ; recalculé à l'ouverture (préférences modifiées)
                readonly property string dayOff: popup.visible ? preferences.dayOffLabel(model.date) : ""
                color: isSelected ? Theme.accentFill : (dayMouse.containsMouse ? Theme.hover : (dayOff !== "" ? Theme.dayOffSurface : "transparent"))
                border.color: isSelected || dayMouse.containsMouse ? Theme.accent : Theme.border
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: model.day
                    // Jours des mois voisins atténués
                    color: dayCell.isSelected ? Theme.accentText
                         : (model.month !== grid.month ? Theme.textFaint : (dayCell.dayOff !== "" ? Theme.danger : Theme.accent))
                    font.pixelSize: 14
                    font.bold: model.date.getDay() === 0  // Mettre en gras le dimanche
                }

                ToolTip.visible: dayMouse.containsMouse && dayOff !== ""
                ToolTip.text: dayOff

                MouseArea {
                    id: dayMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: grid.clicked(model.date)
                }
            }
        }
    }
}
