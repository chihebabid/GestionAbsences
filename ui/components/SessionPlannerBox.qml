import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences
import "qrc:/qml/."
import "../dialogs"

// Planification d'une séance, éventuellement répétée chaque semaine
MyGroupBox {
    id: control
    required property ModuleModel moduleModel
    required property SessionPlanner sessionPlanner
    // Module sélectionné, aussi utilisé pour filtrer les séances
    readonly property alias moduleCombo: wModules
    // request : {moduleId, typeId, date (jj/mm/aaaa), start (hh:mm), duration, weeks, skipDaysOff}
    signal planRequested(var request)

    // Date (jj/mm/aaaa) et heure (minutes, -1 : inchangée) choisies dans le calendrier
    function prefill(date, minutes) {
        collapsed = false
        chkRepeat.checked = false
        dateField.text = date
        if (minutes >= 0)
            timeSpin.value = Math.max(timeSpin.from, Math.min(timeSpin.to, minutes))
        btnPlanifier.forceActiveFocus()
    }

    PopupDate {
        id: calendarPopup
        onDateSelected: text => dateField.text = text
    }

    // Repliée pendant l'appel, pour laisser la place à la liste des étudiants
    property bool collapsed: false
    // -1 : hauteur du contenu
    Layout.preferredHeight: collapsed ? 40 : -1
    title: (collapsed ? "▸ " : "▾ ") + qsTr("Planifier une séance")
    TapHandler {
        parent: control.label
        onTapped: control.collapsed = !control.collapsed
    }

    ColumnLayout {
        visible: !control.collapsed
        width: parent.width
        spacing: 8

        // Module et type de cours
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            MyText {
                text: "Module :"
            }

            MyComboBox {
                id: wModules
                selectFirst: true
                Layout.fillWidth: true
                // Largeur indépendante du nom du module le plus long
                Layout.preferredWidth: 200
                textRole: "name"
                model: control.moduleModel
            }

            MyText {
                text: "Type :"
            }

            MyComboBox {
                id: courseTypeCombo
                selectFirst: true
                Layout.preferredWidth: 120
                textRole: "name"
                model: courseTypeModel
                currentIndex: 0
            }
        }

        // Date, horaire et validation
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            MyText {
                text: "Date :"
            }

            MyTextField {
                id: dateField
                Layout.preferredWidth: 120
                // Rétrécit si la fenêtre est étroite
                Layout.fillWidth: true
                Layout.minimumWidth: 100
                Layout.maximumWidth: 120
                text: Qt.formatDate(new Date(), "dd/MM/yyyy")
                MouseArea {
                    anchors.fill: dateField
                    //cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        calendarPopup.openAt(dateField.text)
                    }
                }
            }

            MyText {
                text: "Heure début :"
            }

            TimeSpinBox {
                id: timeSpin
                Layout.preferredWidth: 120
                // Rétrécit si la fenêtre est étroite
                Layout.fillWidth: true
                Layout.minimumWidth: 100
                Layout.maximumWidth: 120
                from: 8 * 60 // 08:00 en minutes
                to: 18 * 60 // 18:00 en minutes
                value: from // Initialiser à 08:00
                Component.onCompleted: {
                    // Heure courante
                    let now = new Date()
                    let currentMinutes = now.getHours(
                            ) * 60 + now.getMinutes()

                    // Arrondi au multiple de 15 le plus proche
                    let rounded = Math.round(currentMinutes / 15) * 15

                    // Limiter dans l’intervalle autorisé
                    if (rounded < from)
                        value = from
                    else if (rounded > to)
                        value = to
                    else
                        value = rounded
                }
            }

            MyText {
                text: "Durée :"
            }

            TimeSpinBox {
                id: dureeSpin
                Layout.preferredWidth: 120
                // Rétrécit si la fenêtre est étroite
                Layout.fillWidth: true
                Layout.minimumWidth: 100
                Layout.maximumWidth: 120
                from: 15 // 15 minutes
                to: 3 * 60 // 3 heures en minutes
                value: from
                Component.onCompleted: {
                    value = 90
                }
            }

            // Pousse le bouton vers la droite
            Item {
                Layout.fillWidth: true
            }

            MyButton {
                id: btnPlanifier
                text: "Planifier"
                enabled: wModules.currentIndex !== -1
                onClicked: control.planRequested({
                    "moduleId": control.moduleModel.getId(wModules.currentIndex),
                    "typeId": courseTypeCombo.model.getId(courseTypeCombo.currentIndex),
                    "date": dateField.text,
                    "start": timeSpin.timeText,
                    "duration": dureeSpin.value,
                    "weeks": chkRepeat.checked ? repeatWeeks.value : 1,
                    "skipDaysOff": chkRepeat.checked && chkSkipDaysOff.checked
                })
            }
        }

        // Répéter la séance chaque semaine (ligne à part : la ligne précédente est déjà pleine)
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            CheckBox {
                id: chkRepeat
                text: "Répéter chaque semaine"
            }

            MySpinBox {
                id: repeatWeeks
                Layout.preferredWidth: 120
                enabled: chkRepeat.checked
                from: 2
                to: 20
                value: 14
                textFromValue: function (value, locale) {
                    return value + " sem."
                }
                valueFromText: function (text, locale) {
                    return parseInt(text)
                }
            }

            CheckBox {
                id: chkSkipDaysOff
                text: "Sauf jours fériés et vacances"
                enabled: chkRepeat.checked
                checked: true
            }

            // Séances qui seront créées, et dates exclues
            Text {
                Layout.fillWidth: true
                elide: Text.ElideRight
                visible: chkRepeat.checked && chkSkipDaysOff.checked
                font.pixelSize: 12
                color: Theme.textMuted
                property var skipped: {
                    // Dépendances : recalculé si les vacances ou les jours fériés changent
                    preferences.country
                    return visible ? control.sessionPlanner.findDaysOff(dateField.text, repeatWeeks.value) : []
                }
                text: (repeatWeeks.value - skipped.length) + " séance(s)"
                      + (skipped.length > 0 ? ", " + skipped.length + " date(s) exclue(s)" : "")
                ToolTip.visible: skippedHover.hovered && skipped.length > 0
                ToolTip.text: skipped.join("\n")
                HoverHandler { id: skippedHover }
            }

            Item {
                Layout.fillWidth: true
                visible: !chkRepeat.checked || !chkSkipDaysOff.checked
            }
        }
    }
}
