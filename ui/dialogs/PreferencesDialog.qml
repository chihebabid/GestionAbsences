import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import com.enhancetech.absences
import "qrc:/qml/."

// Préférences : modifiées dans la boîte de dialogue, enregistrées à la validation seulement
MyDialog {
    id: control
    title: "Préférences"
    acceptText: "Enregistrer"
    width: Math.min((Overlay.overlay ? Overlay.overlay.width : 800) - 40, 720)
    height: Math.min((Overlay.overlay ? Overlay.overlay.height : 600) - 40, 680)

    // Année universitaire dont les jours fériés sont affichés
    property int startYear: databaseManager.educationYear[0]
    // Valeurs en cours d'édition : [{date, label, approximate, excluded}] et [{from, to, label}]
    property var holidays: []
    property var periods: []
    // Jours fériés cochés ou décochés, toutes années confondues : {date: excluded}
    property var edits: ({})
    // Valeurs par défaut demandées : oublier les jours décochés de toutes les années
    property bool resetHolidays: false

    function show() {
        startYear = databaseManager.educationYear[0]
        load(preferences, preferences.periods())
        tabs.currentIndex = 0
        open()
    }

    function load(values, newPeriods) {
        warningSpin.value = values.warningThreshold
        criticalSpin.value = values.criticalThreshold
        hourlyRadio.checked = values.hourly
        sessionsRadio.checked = !values.hourly
        lateCheck.checked = values.latePerAbsence > 0
        lateSpin.value = values.latePerAbsence > 0 ? values.latePerAbsence : 3
        subjectField.text = values.mailSubject
        bodyArea.text = values.mailBody
        let button = themeRow.children.find(b => b.value === values.theme)
        if (button)
            button.checked = true
        let index = countryCombo.model.indexOf(values.country)
        countryCombo.currentIndex = index >= 0 ? index : countryCombo.count - 1
        periods = newPeriods
        periodError.text = ""
        edits = ({})
        resetHolidays = false
        reloadHolidays()
    }

    function selectedCountry() {
        // Dernier choix : aucun pays
        return countryCombo.currentIndex < preferences.countries.length ? preferences.countries[countryCombo.currentIndex] : ""
    }

    function reloadHolidays() {
        holidays = preferences.holidays(selectedCountry(), startYear).map(h => {
            if (edits[h.date] !== undefined)
                h.excluded = edits[h.date]
            else if (resetHolidays)
                h.excluded = true
            return h
        })
    }

    // Tous les jours fériés redeviennent sans cours, y compris ceux des autres années
    function resetToDefaults() {
        load(preferences.defaults(), preferences.defaults().periods)
        resetHolidays = true
        reloadHolidays()
    }

    onAccepted: preferences.save({
        "warningThreshold": warningSpin.value,
        "criticalThreshold": criticalSpin.value,
        "hourly": hourlyRadio.checked,
        "latePerAbsence": lateCheck.checked ? lateSpin.value : 0,
        "mailSubject": subjectField.text,
        "mailBody": bodyArea.text,
        "theme": themeButtons.checkedButton.value,
        "country": selectedCountry(),
        "resetHolidays": resetHolidays,
        "holidays": Object.keys(edits).map(date => ({ "date": date, "excluded": edits[date] })),
        "periods": periods
    })

    PopupDate {
        id: periodCalendar
        property var field: null
        onDateSelected: text => field.text = text
    }

    // Import de jours fériés et de vacances depuis un calendrier
    FileDialog {
        id: calendarFile
        title: "Importer un calendrier"
        nameFilters: ["Fichiers iCalendar (*.ics)"]
        onAccepted: control.importCalendar(selectedFile)
    }

    function parseDate(text) {
        let parts = text.split("/")
        return new Date(parts[2], parts[1] - 1, parts[0])
    }

    // Tous les jours de la période sont déjà fériés ou en vacances
    function isCovered(period) {
        let ranges = periods.map(p => ({ "from": parseDate(p.from), "to": parseDate(p.to) }))
                .concat(holidays.filter(h => h.excluded).map(h => ({ "from": parseDate(h.date), "to": parseDate(h.date) })))
        let last = parseDate(period.to)
        for (let day = parseDate(period.from); day <= last; day.setDate(day.getDate() + 1)) {
            if (!ranges.some(r => r.from <= day && day <= r.to))
                return false
        }
        return true
    }

    function importCalendar(file) {
        let result = preferences.readCalendar(file, startYear)
        periodError.text = result.error
        if (result.error !== "")
            return
        let skipped = []
        if (result.outside > 0)
            skipped.push(result.outside + " hors de l'année " + startYear + " - " + (startYear + 1))
        if (result.timed > 0)
            skipped.push(result.timed + " à heure fixe")
        let notes = skipped.length > 0 ? "Événements ignorés : " + skipped.join(", ") + "." : ""
        if (result.partial > 0)
            notes += (notes !== "" ? "\n" : "") + result.partial + " répétition(s) non annuelle(s) : seule la première date est lue."
        if (result.days.length === 0) {
            periodError.text = "Aucun jour férié ni vacances à importer. " + notes
            return
        }
        importDialog.notes = notes
        importDialog.days = result.days.map(d => {
            d.known = isCovered(d)
            // Proposés cochés : les nouveaux jours, sauf les simples célébrations
            d.selected = !d.known && !d.observance
            return d
        })
        importDialog.open()
    }

    MyDialog {
        id: importDialog
        title: "Importer pour " + control.startYear + " - " + (control.startYear + 1)
        acceptText: "Ajouter"
        width: Math.min((Overlay.overlay ? Overlay.overlay.width : 800) - 40, 600)
        height: Math.min((Overlay.overlay ? Overlay.overlay.height : 600) - 40, 520)
        property var days: []
        property string notes: ""

        onAccepted: control.periods = control.periods.concat(days.filter(d => d.selected)
                                        .map(d => ({ "from": d.from, "to": d.to, "label": d.label })))

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            ListView {
                id: importList
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: importDialog.days
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                delegate: CheckBox {
                    width: ListView.view.width
                    implicitHeight: 28
                    topPadding: 0
                    bottomPadding: 0
                    text: (modelData.from === modelData.to ? modelData.from : modelData.from + " - " + modelData.to) + "  " + modelData.label
                          + (modelData.known ? "  (déjà présent)" : (modelData.observance ? "  (célébration)" : ""))
                    checked: modelData.selected
                    onToggled: importDialog.days[index].selected = checked
                }
            }
            Hint {
                visible: importDialog.notes !== ""
                text: importDialog.notes
            }
            Hint {
                text: "Si une date importée remplace une fête religieuse estimée, décochez ensuite l'estimation dans la liste des jours fériés."
            }
        }
    }

    component Hint: Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        font.pixelSize: 12
        color: Theme.textMuted
    }

    component Heading: Text {
        font.pixelSize: 14
        font.bold: true
        color: Theme.accentStrong
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        TabBar {
            id: tabs
            Layout.fillWidth: true
            TabButton { text: "Alertes et calcul" }
            TabButton { text: "E-mail" }
            TabButton { text: "Jours fériés et vacances" }
            TabButton { text: "Affichage" }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: tabs.currentIndex

            // Seuils et règles de calcul
            ColumnLayout {
                spacing: 6

                Heading { text: "Seuils du taux d'absence" }
                GridLayout {
                    columns: 2
                    columnSpacing: 8
                    MyText { text: "Alerte (orange) au-delà de :" }
                    MySpinBox {
                        id: warningSpin
                        Layout.preferredWidth: 120
                        from: 1
                        to: 99
                        textFromValue: value => value + " %"
                        valueFromText: text => parseInt(text)
                        // Le seuil critique reste supérieur au seuil d'alerte
                        onValueChanged: if (criticalSpin.value <= value) criticalSpin.value = value + 1
                    }
                    MyText { text: "Critique (rouge) au-delà de :" }
                    MySpinBox {
                        id: criticalSpin
                        Layout.preferredWidth: 120
                        from: 2
                        to: 100
                        textFromValue: value => value + " %"
                        valueFromText: text => parseInt(text)
                        onValueChanged: if (warningSpin.value >= value) warningSpin.value = value - 1
                    }
                }

                Heading {
                    Layout.topMargin: 8
                    text: "Calcul du taux"
                }
                RadioButton {
                    id: sessionsRadio
                    text: "Par séances : chaque séance compte pour une"
                    implicitHeight: 34
                }
                RadioButton {
                    id: hourlyRadio
                    text: "Par volume horaire : chaque séance compte selon sa durée"
                    implicitHeight: 34
                }
                RowLayout {
                    CheckBox {
                        id: lateCheck
                        text: "Convertir les retards en absences :"
                    }
                    MySpinBox {
                        id: lateSpin
                        Layout.preferredWidth: 130
                        enabled: lateCheck.checked
                        from: 1
                        to: 10
                        textFromValue: value => value + (value > 1 ? " retards" : " retard")
                        valueFromText: text => parseInt(text)
                    }
                    MyText {
                        leftPadding: 0
                        text: "= 1 absence"
                    }
                }
                Hint {
                    text: "La conversion est proportionnelle : si 3 retards valent une absence, un seul retard compte pour 1/3. "
                          + "Ces règles s'appliquent à la Synthèse, aux Statistiques, aux exports et aux alertes."
                }
                Item { Layout.fillHeight: true }
            }

            // Modèle d'e-mail
            ColumnLayout {
                spacing: 6

                Heading { text: "Objet" }
                MyTextField {
                    id: subjectField
                    Layout.fillWidth: true
                }
                Heading { text: "Message" }
                ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    TextArea {
                        id: bodyArea
                        wrapMode: TextArea.Wrap
                        topPadding: 12
                        bottomPadding: 12
                        font.pixelSize: 14
                        background: Rectangle {
                            color: Theme.surface
                            radius: 5
                            border.color: Theme.accent
                            border.width: bodyArea.activeFocus ? 3 : 2
                        }
                    }
                }
                Hint {
                    text: "Variables : {module}, {seuil} et {taux} (taux de l'étudiant). Sans {taux}, un seul message est adressé à "
                          + "tous en copie cachée ; avec {taux}, un message individuel est proposé pour chaque étudiant."
                }
            }

            // Jours fériés et vacances
            ColumnLayout {
                spacing: 6

                RowLayout {
                    Layout.fillWidth: true
                    MyText {
                        leftPadding: 0
                        text: "Jours fériés :"
                    }
                    MyComboBox {
                        id: countryCombo
                        Layout.preferredWidth: 160
                        model: preferences.countries.concat(["Aucun"])
                        onActivated: control.reloadHolidays()
                    }
                    Item { Layout.fillWidth: true }
                    MyButton {
                        implicitWidth: 40
                        implicitHeight: 34
                        text: "<"
                        onClicked: yearRow.change(-1)
                    }
                    MyText {
                        id: yearRow
                        text: control.startYear + " - " + (control.startYear + 1)
                        function change(step) {
                            control.startYear += step
                            control.reloadHolidays()
                        }
                    }
                    MyButton {
                        implicitWidth: 40
                        implicitHeight: 34
                        text: ">"
                        onClicked: yearRow.change(1)
                    }
                }

                ListView {
                    id: holidayList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: control.holidays
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    delegate: CheckBox {
                        width: ListView.view.width
                        implicitHeight: 28
                        topPadding: 0
                        bottomPadding: 0
                        text: modelData.date + "  " + modelData.label + (modelData.approximate ? "  (date estimée, à un jour près)" : "")
                        checked: modelData.excluded
                        onToggled: control.edits[modelData.date] = checked
                    }
                }
                Hint {
                    text: "Décochez un jour travaillé. Si une fête religieuse est décalée, décochez la date estimée et ajoutez la bonne ci-dessous."
                }

                RowLayout {
                    Layout.fillWidth: true
                    Heading {
                        Layout.fillWidth: true
                        text: "Vacances et autres jours sans cours"
                    }
                    MyButton {
                        text: "Importer .ics..."
                        implicitHeight: 34
                        onClicked: calendarFile.open()
                    }
                }
                ListView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 84
                    clip: true
                    model: control.periods
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    delegate: RowLayout {
                        width: ListView.view.width
                        height: 28
                        Text {
                            color: Theme.text
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            font.pixelSize: 14
                            text: (modelData.from === modelData.to ? modelData.from : modelData.from + " - " + modelData.to)
                                  + "  " + modelData.label
                        }
                        MyButton {
                            implicitHeight: 26
                            topInset: 0
                            bottomInset: 0
                            topPadding: 0
                            bottomPadding: 0
                            text: "Retirer"
                            onClicked: control.periods = control.periods.filter((p, i) => i !== index)
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    MyTextField {
                        id: periodFrom
                        Layout.preferredWidth: 115
                        placeholderText: "Du"
                        readOnly: true
                        onPressed: {
                            periodCalendar.field = periodFrom
                            periodCalendar.openAt(text)
                        }
                    }
                    MyTextField {
                        id: periodTo
                        Layout.preferredWidth: 115
                        placeholderText: "Au"
                        readOnly: true
                        onPressed: {
                            periodCalendar.field = periodTo
                            periodCalendar.openAt(text !== "" ? text : periodFrom.text)
                        }
                    }
                    MyTextField {
                        id: periodLabel
                        Layout.fillWidth: true
                        placeholderText: "Libellé (ex. Vacances d'hiver)"
                    }
                    MyButton {
                        text: "Ajouter"
                        onClicked: {
                            // Un seul jour : la fin peut être omise
                            let to = periodTo.text !== "" ? periodTo.text : periodFrom.text
                            periodError.text = preferences.checkPeriod(periodFrom.text, to)
                            if (periodError.text !== "")
                                return
                            control.periods = control.periods.concat([{ "from": periodFrom.text, "to": to, "label": periodLabel.text }])
                            periodFrom.text = ""
                            periodTo.text = ""
                            periodLabel.text = ""
                        }
                    }
                }
                Text {
                    id: periodError
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    visible: text !== ""
                    color: Theme.danger
                    font.pixelSize: 12
                }
            }

            // Apparence
            ColumnLayout {
                spacing: 6

                Heading { text: "Thème" }
                ButtonGroup {
                    id: themeButtons
                    buttons: themeRow.children
                }
                Row {
                    id: themeRow
                    spacing: 16
                    component ThemeButton: RadioButton {
                        property string value
                    }
                    ThemeButton { text: "Clair"; value: "light"; checked: true }
                    ThemeButton { text: "Sombre"; value: "dark" }
                    ThemeButton { text: "Système"; value: "system" }
                }
                Hint {
                    text: "« Système » suit le mode clair ou sombre de l'ordinateur. Les exports PDF restent toujours en clair."
                }
                Item { Layout.fillHeight: true }
            }
        }

        MyButton {
            text: "Valeurs par défaut"
            implicitHeight: 34
            onClicked: control.resetToDefaults()
        }
    }
}
