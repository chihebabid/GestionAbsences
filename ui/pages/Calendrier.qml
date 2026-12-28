import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import com.enhancetech.absences
import "qrc:/qml/."

// Emploi du temps : séances de la semaine ou du mois. Un clic sur une séance ouvre son appel,
// un clic sur un créneau libre ouvre la planification à cette date
Rectangle {
    id: calendrierInterface
    color: "transparent"

    // Séance cliquée (élément de AgendaModel.sessions), traitée par Main.qml
    signal sessionActivated(var session)
    // Créneau libre cliqué : jour (jj/mm/aaaa), minutes (-1 : heure non précisée) et section (-1 : toutes)
    signal slotActivated(string date, int minutes, int sectionId)

    AgendaModel {
        id: agendaModel
    }

    readonly property var calendarLocale: Qt.locale("fr_TN")
    readonly property var stateColors: ({
        "marked": Theme.present,    // Pointée
        "missing": Theme.warning,   // Passée sans appel
        "planned": Theme.accent    // À venir
    })

    property bool monthView: false
    // Un jour de la période affichée
    property date currentDate: new Date()
    property string today: isoDate(new Date())

    // Jours affichés (aaaa-mm-jj), séances par jour et jours fériés
    property var days: []
    property var sessionsByDay: ({})
    property var daysOff: ({})

    // Plage horaire de la semaine, élargie si une séance en sort
    property int firstHour: 8
    property int lastHour: 18

    function isoDate(date) {
        return Qt.formatDate(date, "yyyy-MM-dd")
    }

    function parseIso(text) {
        let parts = text.split("-")
        return new Date(parts[0], parts[1] - 1, parts[2])
    }

    function addDays(date, count) {
        return new Date(date.getFullYear(), date.getMonth(), date.getDate() + count)
    }

    function monday(date) {
        return addDays(date, -((date.getDay() + 6) % 7))
    }

    // Période précédente ou suivante
    function move(step) {
        currentDate = monthView ? new Date(currentDate.getFullYear(), currentDate.getMonth() + step, 1)
                                : addDays(currentDate, 7 * step)
        reload()
    }

    function showWeekOf(day) {
        currentDate = parseIso(day)
        monthView = false
        reload()
    }

    function reload() {
        today = isoDate(new Date())
        let first, count
        if (monthView) {
            let monthStart = new Date(currentDate.getFullYear(), currentDate.getMonth(), 1)
            let monthEnd = new Date(currentDate.getFullYear(), currentDate.getMonth() + 1, 0)
            first = monday(monthStart)
            // Semaines entières couvrant le mois
            count = Math.ceil((((monthStart.getDay() + 6) % 7) + monthEnd.getDate()) / 7) * 7
        } else {
            first = monday(currentDate)
            count = 7
        }
        let newDays = []
        for (let i = 0; i < count; ++i)
            newDays.push(isoDate(addDays(first, i)))

        let sectionId = selectedSectionId()
        let byDay = {}
        let start = 8, end = 18
        for (let s of agendaModel.sessions(newDays[0], newDays[count - 1], sectionId)) {
            if (!byDay[s.date])
                byDay[s.date] = []
            byDay[s.date].push(s)
            start = Math.min(start, Math.floor(s.begin / 60))
            end = Math.max(end, Math.min(24, Math.ceil((s.begin + s.duration) / 60)))
        }
        for (let day in byDay)
            layoutDay(byDay[day])
        // Dimanche affiché seulement s'il a des séances
        if (!monthView && !byDay[newDays[6]])
            newDays.pop()
        firstHour = start
        lastHour = end
        daysOff = agendaModel.daysOff(newDays[0], newDays[newDays.length - 1])
        sessionsByDay = byDay
        days = newDays
    }

    // Séances simultanées (plusieurs sections) côte à côte : lane (colonne) et lanes (nombre de colonnes)
    function layoutDay(sessions) {
        let group = [], ends = [], groupEnd = -1
        let closeGroup = () => {
            for (let s of group)
                s.lanes = ends.length
            group = []
            ends = []
        }
        // Séances déjà triées par heure de début
        for (let s of sessions) {
            if (s.begin >= groupEnd)
                closeGroup()
            let lane = ends.findIndex(e => e <= s.begin)
            if (lane < 0)
                lane = ends.length
            ends[lane] = s.begin + s.duration
            s.lane = lane
            group.push(s)
            groupEnd = Math.max(groupEnd, s.begin + s.duration)
        }
        closeGroup()
    }

    function selectedSectionId() {
        return sectionCombo.currentIndex > 0 ? sectionModel.getSectionId(sectionCombo.currentIndex - 1) : -1
    }

    function activateSlot(day, minutes) {
        slotActivated(day.split("-").reverse().join("/"), minutes, selectedSectionId())
    }

    // Sections proposées : toutes, puis chaque section (la section choisie est conservée)
    function reloadSections() {
        let previous = sectionCombo.currentText
        let names = ["Toutes les sections"].concat(sectionModel.names())
        sectionCombo.model = names
        sectionCombo.currentIndex = Math.max(0, names.indexOf(previous))
    }

    // Appelé par Main.qml à l'affichage de l'onglet
    function refresh() {
        reloadSections()
        reload()
    }

    Component.onCompleted: refresh()

    function describe(s) {
        return s.start + " - " + s.end + "\n" + s.module + " (" + s.type + ")\n" + s.section + "\n"
                + (s.state === "marked" ? "Appel fait" : (s.state === "missing" ? "Appel non fait" : "À venir"))
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 10

        // Navigation, vue et section
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            MyButton {
                implicitWidth: 40
                implicitHeight: 40
                text: "<"
                onClicked: calendrierInterface.move(-1)
            }
            MyButton {
                implicitHeight: 40
                text: "Aujourd'hui"
                onClicked: {
                    calendrierInterface.currentDate = new Date()
                    calendrierInterface.reload()
                }
            }
            MyButton {
                implicitWidth: 40
                implicitHeight: 40
                text: ">"
                onClicked: calendrierInterface.move(1)
            }
            Text {
                Layout.fillWidth: true
                elide: Text.ElideRight
                font.pixelSize: 16
                font.bold: true
                color: Theme.accent
                text: {
                    let locale = calendrierInterface.calendarLocale
                    if (calendrierInterface.monthView)
                        return calendrierInterface.currentDate.toLocaleDateString(locale, "MMMM yyyy")
                    if (calendrierInterface.days.length === 0)
                        return ""
                    let days = calendrierInterface.days
                    return calendrierInterface.parseIso(days[0]).toLocaleDateString(locale, "d MMM") + " - "
                            + calendrierInterface.parseIso(days[days.length - 1]).toLocaleDateString(locale, "d MMM yyyy")
                }
            }
            MyComboBox {
                id: sectionCombo
                Layout.preferredWidth: 190
                model: ["Toutes les sections"]
                onActivated: calendrierInterface.reload()
            }
            MyComboBox {
                id: viewCombo
                Layout.preferredWidth: 120
                model: ["Semaine", "Mois"]
                currentIndex: calendrierInterface.monthView ? 1 : 0
                onActivated: index => {
                    calendrierInterface.monthView = index === 1
                    // Rétablir la liaison rompue par le choix de l'utilisateur
                    currentIndex = Qt.binding(() => calendrierInterface.monthView ? 1 : 0)
                    calendrierInterface.reload()
                }
            }
        }

        // Légende et export
        RowLayout {
            Layout.fillWidth: true
            spacing: 16
            Repeater {
                model: [{ "color": stateColors.marked, "label": "Appel fait" },
                        { "color": stateColors.missing, "label": "Passée sans appel" },
                        { "color": stateColors.planned, "label": "À venir" },
                        { "color": Theme.dayOffSurface, "label": "Férié ou vacances" }]
                Row {
                    spacing: 4
                    Rectangle {
                        width: 14
                        height: 14
                        radius: 3
                        anchors.verticalCenter: parent.verticalCenter
                        color: modelData.color
                        border.color: Theme.border
                    }
                    Text {
                        text: modelData.label
                        font.pixelSize: 12
                        color: Theme.textMuted
                    }
                }
            }
            Item { Layout.fillWidth: true }
            MyButton {
                implicitHeight: 36
                text: "Exporter .ics"
                onClicked: databaseManager.exportCalendar(calendrierInterface.selectedSectionId(), sectionCombo.currentText)
            }
        }

        // Noms des jours
        Row {
            Layout.fillWidth: true
            Layout.leftMargin: calendrierInterface.monthView ? 0 : weekView.hoursWidth
            Repeater {
                model: calendrierInterface.monthView ? calendrierInterface.days.slice(0, 7) : calendrierInterface.days
                Rectangle {
                    readonly property bool isToday: !calendrierInterface.monthView && modelData === calendrierInterface.today
                    width: parent.width / (calendrierInterface.monthView ? 7 : calendrierInterface.days.length)
                    height: 30
                    color: isToday ? Theme.accentFillStrong : Theme.accentFill
                    border.color: Theme.border
                    Text {
                        anchors.centerIn: parent
                        color: Theme.accentText
                        font.pixelSize: 13
                        font.bold: true
                        text: calendrierInterface.parseIso(modelData).toLocaleDateString(
                                  calendrierInterface.calendarLocale, calendrierInterface.monthView ? "dddd" : "ddd d")
                    }
                }
            }
        }

        // Semaine : une colonne par jour, à l'échelle des heures
        Flickable {
            id: weekView
            readonly property int hoursWidth: 44
            readonly property real hourHeight: Math.max(44, height / (lastHour - firstHour))
            readonly property real dayWidth: (width - hoursWidth) / Math.max(1, calendrierInterface.days.length)
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !calendrierInterface.monthView
            clip: true
            contentHeight: hourHeight * (lastHour - firstHour)
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            // Jours fériés et vacances
            Repeater {
                model: calendrierInterface.monthView ? [] : calendrierInterface.days
                Rectangle {
                    readonly property string dayOff: calendrierInterface.daysOff[modelData] || ""
                    x: weekView.hoursWidth + index * weekView.dayWidth
                    width: weekView.dayWidth
                    height: weekView.contentHeight
                    color: dayOff !== "" ? Theme.dayOffSurface : Theme.surface
                    border.color: Theme.gridLine
                    Text {
                        width: parent.width - 8
                        x: 4
                        y: 4
                        text: parent.dayOff
                        wrapMode: Text.WordWrap
                        horizontalAlignment: Text.AlignHCenter
                        color: Theme.danger
                        font.pixelSize: 12
                    }
                }
            }

            // Créneaux libres : la demi-heure survolée est proposée à la planification
            Repeater {
                model: calendrierInterface.monthView ? [] : calendrierInterface.days
                MouseArea {
                    id: slotMouse
                    readonly property string day: modelData
                    // Début de la demi-heure survolée, limité aux heures de planification (8 h à 18 h)
                    readonly property int minutes: Math.max(8 * 60, Math.min(18 * 60,
                                firstHour * 60 + Math.floor(mouseY / weekView.hourHeight * 2) * 30))
                    x: weekView.hoursWidth + index * weekView.dayWidth
                    width: weekView.dayWidth
                    height: weekView.contentHeight
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: calendrierInterface.activateSlot(day, minutes)
                    Rectangle {
                        visible: slotMouse.containsMouse
                        x: 2
                        y: (slotMouse.minutes / 60 - firstHour) * weekView.hourHeight
                        width: parent.width - 4
                        height: weekView.hourHeight / 2
                        radius: 4
                        color: Theme.hover
                        border.color: Theme.accent
                        Text {
                            anchors.centerIn: parent
                            text: "+ " + String(Math.floor(slotMouse.minutes / 60)).padStart(2, "0") + ":"
                                  + String(slotMouse.minutes % 60).padStart(2, "0")
                            font.pixelSize: 11
                            color: Theme.accent
                        }
                    }
                }
            }

            // Heures
            Repeater {
                model: calendrierInterface.monthView ? 0 : lastHour - firstHour
                Item {
                    y: index * weekView.hourHeight
                    width: weekView.width
                    Rectangle {
                        x: weekView.hoursWidth
                        width: parent.width - x
                        height: 1
                        color: Theme.gridLine
                    }
                    Text {
                        text: String(firstHour + index).padStart(2, "0") + ":00"
                        font.pixelSize: 11
                        color: Theme.textFaint
                    }
                }
            }

            // Séances
            Repeater {
                model: calendrierInterface.monthView ? [] : calendrierInterface.days
                Item {
                    x: weekView.hoursWidth + index * weekView.dayWidth
                    width: weekView.dayWidth
                    Repeater {
                        model: calendrierInterface.sessionsByDay[modelData] || []
                        Rectangle {
                            x: 2 + modelData.lane * width
                            y: (modelData.begin / 60 - firstHour) * weekView.hourHeight + 1
                            width: (weekView.dayWidth - 4) / modelData.lanes
                            height: Math.max(16, modelData.duration / 60 * weekView.hourHeight - 2)
                            radius: 4
                            color: calendrierInterface.stateColors[modelData.state]
                            border.color: Theme.surface
                            opacity: weekMouse.containsMouse ? 0.85 : 1
                            Text {
                                anchors.fill: parent
                                anchors.margins: 4
                                clip: true
                                color: Theme.statusText
                                font.pixelSize: 11
                                wrapMode: Text.Wrap
                                elide: Text.ElideRight
                                text: modelData.start + " " + modelData.module + " (" + modelData.type + ")\n" + modelData.section
                            }
                            ToolTip.visible: weekMouse.containsMouse
                            ToolTip.text: calendrierInterface.describe(modelData)
                            MouseArea {
                                id: weekMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: calendrierInterface.sessionActivated(modelData)
                            }
                        }
                    }
                }
            }
        }

        // Mois : une case par jour. Un clic sur le numéro du jour affiche sa semaine
        Grid {
            id: monthGrid
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: calendrierInterface.monthView
            columns: 7
            readonly property real cellHeight: height / Math.max(1, calendrierInterface.days.length / 7)
            Repeater {
                model: calendrierInterface.monthView ? calendrierInterface.days : []
                Rectangle {
                    id: monthCell
                    readonly property var sessions: calendrierInterface.sessionsByDay[modelData] || []
                    readonly property string dayOff: calendrierInterface.daysOff[modelData] || ""
                    readonly property string day: modelData
                    readonly property bool inMonth: calendrierInterface.parseIso(modelData).getMonth()
                                                    === calendrierInterface.currentDate.getMonth()
                    // Lignes disponibles sous le numéro du jour ; la dernière indique le reste
                    readonly property int slots: Math.max(1, Math.floor((height - 24) / 18))
                    readonly property int shown: sessions.length <= slots ? sessions.length : slots - 1
                    width: monthGrid.width / 7
                    height: monthGrid.cellHeight
                    color: dayOff !== "" ? Theme.dayOffSurface : (inMonth ? Theme.surface : Theme.surfaceDim)
                    border.color: modelData === calendrierInterface.today ? Theme.accent : Theme.border
                    border.width: modelData === calendrierInterface.today ? 2 : 1
                    clip: true

                    // Clic à côté des séances : planifier ce jour-là
                    MouseArea {
                        id: cellMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: calendrierInterface.activateSlot(monthCell.day, -1)
                    }
                    Text {
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        anchors.margins: 3
                        visible: cellMouse.containsMouse && monthCell.sessions.length < monthCell.slots
                        text: "+ Planifier"
                        font.pixelSize: 11
                        color: Theme.accent
                    }

                    Column {
                        anchors.fill: parent
                        anchors.margins: 3
                        spacing: 2
                        Text {
                            width: Math.min(implicitWidth, parent.width)
                            height: 16
                            elide: Text.ElideRight
                            text: calendrierInterface.parseIso(monthCell.day).getDate() + (monthCell.dayOff !== "" ? "  " + monthCell.dayOff : "")
                            color: monthCell.dayOff !== "" ? Theme.danger : (monthCell.inMonth ? Theme.accent : Theme.textFaint)
                            font.pixelSize: 12
                            font.bold: true
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: calendrierInterface.showWeekOf(monthCell.day)
                            }
                        }
                        Repeater {
                            model: monthCell.sessions.slice(0, monthCell.shown)
                            Rectangle {
                                width: parent.width
                                height: 16
                                radius: 3
                                color: calendrierInterface.stateColors[modelData.state]
                                Text {
                                    anchors.fill: parent
                                    anchors.leftMargin: 4
                                    verticalAlignment: Text.AlignVCenter
                                    elide: Text.ElideRight
                                    color: Theme.statusText
                                    font.pixelSize: 11
                                    text: modelData.start + " " + modelData.module
                                }
                                ToolTip.visible: monthMouse.containsMouse
                                ToolTip.text: calendrierInterface.describe(modelData)
                                MouseArea {
                                    id: monthMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: calendrierInterface.sessionActivated(modelData)
                                }
                            }
                        }
                        Text {
                            visible: monthCell.sessions.length > monthCell.shown
                            text: "+ " + (monthCell.sessions.length - monthCell.shown) + " autre(s)"
                            color: Theme.accent
                            font.pixelSize: 11
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: calendrierInterface.showWeekOf(monthCell.day)
                            }
                        }
                    }
                }
            }
        }
    }
}
