import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "qrc:/qml/."

Popup {

    width: 320
    height: 360
    modal: true
    focus: true
    anchors.centerIn: Overlay.overlay
    padding: 12

    // Même style que l'interface principale
    background: Rectangle {
        color: "#ffffff"
        radius: 5
        border.color: "#0078d4"
        border.width: 2
    }

    property date selectedDate: new Date()
    property int currentMonth: selectedDate.getMonth()
    property int currentYear: selectedDate.getFullYear()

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
                    if (calendarPopup.currentMonth === 0) {
                        calendarPopup.currentMonth = 11
                        calendarPopup.currentYear--
                    } else {
                        calendarPopup.currentMonth--
                    }
                }
            }

            Label {
                text: {
                    // Créez une date JS
                    var date = new Date(calendarPopup.currentYear, calendarPopup.currentMonth, 1)

                    // Utilisez Qt.locale() pour obtenir les paramètres régionaux de l'utilisateur
                    var locale = Qt.locale()

                    // Formatage selon la locale
                    return date.toLocaleDateString(locale, "MMMM yyyy")
                }
                font.bold: true
                font.pixelSize: 15
                color: "#0078d4"
                Layout.alignment: Qt.AlignHCenter
            }
            MyButton {
                implicitWidth: 40
                implicitHeight: 34
                text: ">"
                onClicked: {
                    if (calendarPopup.currentMonth === 11) {
                        calendarPopup.currentMonth = 0
                        calendarPopup.currentYear++
                    } else {
                        calendarPopup.currentMonth++
                    }
                }
            }
        }

        // Affichage des jours de la semaine
        DayOfWeekRow {
            Layout.fillWidth: true
            locale: Qt.locale()
        }

        // Grille des jours
        MonthGrid {
            id: grid
            Layout.fillWidth: true
            Layout.fillHeight: true

            month: calendarPopup.currentMonth
            year: calendarPopup.currentYear
            locale: Qt.locale()

            onClicked: (date) => {
                calendarPopup.selectedDate = date
                dateField.text=Qt.formatDate(date, "dd/MM/yyyy")
                calendarPopup.close()
            }

            delegate: Rectangle {
                id: dayCell
                width: 40
                height: 40
                radius: 5
                readonly property bool isSelected: model.date.getDate() === calendarPopup.selectedDate.getDate()
                       && model.date.getMonth() === calendarPopup.selectedDate.getMonth()
                       && model.date.getFullYear() === calendarPopup.selectedDate.getFullYear()
                color: isSelected ? "#0078d4" : (dayMouse.containsMouse ? "#e5f1fb" : "transparent")
                border.color: isSelected || dayMouse.containsMouse ? "#0078d4" : "#d0d0d0"
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: model.day
                    // Jours des mois voisins atténués
                    color: dayCell.isSelected ? "#ffffff" : (model.month === grid.month ? "#0078d4" : "#a0a0a0")
                    font.pixelSize: 14
                    font.bold: model.date.getDay() === 0  // Mettre en gras le dimanche
                }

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

