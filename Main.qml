import QtQuick

import QtQuick.Layouts
import QtQuick.Controls

import QtQuick.Controls.Material
import com.enhancetech.absences
import "."
import "qrc:/qml/."
import "ui/dialogs"
import "ui/components"

ApplicationWindow {
    id: root
    Material.theme: Theme.dark ? Material.Dark : Material.Light
    visible: true
    width: 1000
    height: 740
    title: "Gestion des absences"
    property bool isDatabaseReady: false
    property int currentTab: 0
    AboutDialog {
            id: aboutDialog

    }
    PreferencesDialog {
        id: preferencesDialog
    }
    NewYearDialog {
        id: newYearDialog
    }
    StudentReportDialog {
        id: studentReportDialog
    }

    ColumnLayout {
        anchors.fill: parent

        PageDrawer {
            id: mainDrawer
            // Icon properties
            iconTitle: "Gestion des absences"
            iconSource: "qrc:/icons/enhance.png"
            iconSubtitle: qsTr("Version %1").arg(Qt.application.version)
            // Define the actions to take for each drawer item
            // Drawers 5 and 6 are ignored, because they are used for
            // displaying a spacer and a separator
            actions: {
                "0": function () {
                    mainDrawer.close()
                    databaseManager.openDatabase()
                    //console.log("Item 1 clicked!")
                },
                "1": function () {
                    mainDrawer.close()
                    databaseManager.closeDatabase()
                },
                "2": function () {
                    mainDrawer.close()
                    newYearDialog.show()
                },
                "3": function () {
                    mainDrawer.close()
                    databaseManager.backupDatabase()
                },
                "4": function () {
                    mainDrawer.close()
                    preferencesDialog.show()
                },
                "5": function () {
                    mainDrawer.close()
                    aboutDialog.open()
                },
                "6": function () {
                    mainDrawer.close()
                    Qt.quit()
                }
            }
            recentTitle: "Bases récentes"
            recentItems: databaseManager.recentDatabases
            onRecentClicked: path => databaseManager.openRecentDatabase(path)
            // Define the drawer items
            items: ListModel {
                id: pagesModel

                ListElement {
                    pageTitle: qsTr("Ouvrir")
                    pageIcon: "qrc:/icons/blue-fileopen.svg"
                }

                ListElement {
                    pageTitle: qsTr("Fermer")
                    pageIcon: "qrc:/icons/database-close.svg"
                }

                ListElement {
                    pageTitle: qsTr("Nouvelle année…")
                    pageIcon: "qrc:/icons/new-year.svg"
                }

                ListElement {
                    pageTitle: qsTr("Sauvegarder…")
                    pageIcon: "qrc:/icons/backup.svg"
                }

                ListElement {
                    pageTitle: qsTr("Préférences")
                    pageIcon: "qrc:/icons/preferences.svg"
                }

                ListElement {
                    pageTitle: qsTr("À propos")
                    pageIcon: "qrc:/icons/help-about.svg"
                }

                //    ListElement {
                //                     spacer: true
                //                   }

                //                     ListElement {
                //                          separator: true
                //                       }
                ListElement {
                    pageTitle: qsTr("Quitter")
                    pageIcon: "qrc:/icons/application-exit.svg"
                }
            }
        }

        ToolBar {
            Layout.fillWidth: true
            Rectangle {
                anchors.fill: parent
                gradient: Gradient {
                    GradientStop {
                        position: 0.0
                        color: Theme.gradientTop
                    }
                    GradientStop {
                        position: 1.0
                        color: Theme.background
                    }
                }
            }
            RowLayout {
                spacing: 10

                Rectangle {
                    width: 40
                    height: 40
                    color: mouseArea.containsPress ? Qt.darker(palette.highlight, 1.2) :
                           mouseArea.containsMouse ? palette.highlight : "transparent"

                    Text {
                        anchors.centerIn: parent
                        text: "\u2630" // Hamburger icon unicode
                        font.pixelSize: 16
                        color: Theme.text
                    }

                    MouseArea {
                        id: mouseArea
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: mainDrawer.open()
                    }
                }
            }
        }

        TabBar {
            id: tabBar
            Layout.fillWidth: true
            // Pas de navigation sans base ouverte
            enabled: isDatabaseReady
            currentIndex: currentTab
            onCurrentIndexChanged: currentTab = currentIndex

            TabButton {
                text: "Accueil"
            }
            TabButton {
                text: "Calendrier"
            }
            TabButton {
                text: "Synthèse"
            }
            TabButton {
                text: "Statistiques"
            }
            TabButton {
                text: "Gestion des Sections"
            }
            TabButton {
                text: "Gestion des Modules"
            }
            TabButton {
                text: "Gestion des Étudiants"
            }
        }

        // Aucune base ouverte : proposer d'en ouvrir ou d'en créer une
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !isDatabaseReady

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 16

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "Aucune base de données ouverte"
                    font.pixelSize: 20
                    color: Theme.textMuted
                }

                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 12

                    MyButton {
                        text: "Ouvrir une base"
                        onClicked: databaseManager.openDatabase()
                    }

                    MyButton {
                        text: "Base de l'année " + databaseManager.currentEducationYear[0] + " - " + databaseManager.currentEducationYear[1]
                        ToolTip.visible: hovered
                        ToolTip.text: "Ouvrir la base de l'année universitaire en cours (créée si nécessaire)"
                        onClicked: databaseManager.openCurrentYearDatabase()
                    }

                    MyButton {
                        text: "Nouvelle année…"
                        onClicked: newYearDialog.show()
                    }
                }
            }
        }

        StackLayout {
            id: stack
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: isDatabaseReady
            currentIndex: currentTab

            // Onglet 0
            Loader {
                id: welcomeLoader
                source: isDatabaseReady ? "ui/pages/WelcomeInterface.qml" : ""
                Connections {
                    target: welcomeLoader.item
                    function onStudentActivated(studentId, semestre) { studentReportDialog.show(studentId, semestre) }
                }
            }

            Loader {
                id: calendarLoader
                source: isDatabaseReady ? "ui/pages/Calendrier.qml" : ""
                Connections {
                    target: calendarLoader.item
                    function onSessionActivated(session) {
                        tabBar.currentIndex = 0
                        welcomeLoader.item.openSession(session)
                    }
                    function onSlotActivated(date, minutes, sectionId) {
                        tabBar.currentIndex = 0
                        welcomeLoader.item.planAt(date, minutes, sectionId)
                    }
                }
            }
            Loader {
                id: syntheseLoader
                source: isDatabaseReady ? "ui/pages/Synthese.qml" : ""
                Connections {
                    target: syntheseLoader.item
                    function onStudentActivated(studentId, semestre) { studentReportDialog.show(studentId, semestre) }
                }
            }
            Loader {
                source: isDatabaseReady ? "ui/pages/Statistiques.qml" : ""
            }

            // Onglet 1
            Loader {
                source: isDatabaseReady ? "ui/pages/GestionSections.qml" : ""
            }

            // Onglet 2
            Loader {
                source: isDatabaseReady ? "ui/pages/GestionModules.qml" : ""
            }

            // Onglet 2
            Loader {
                id: studentsLoader
                source: isDatabaseReady ? "ui/pages/GestionEtudiants.qml" : ""
                Connections {
                    target: studentsLoader.item
                    function onStudentActivated(studentId, semestre) { studentReportDialog.show(studentId, semestre) }
                }
            }


        }
    }

    // Les onglets restent chargés : rafraîchir l'onglet affiché avec les données à jour
    onCurrentTabChanged: refreshCurrentPage()

    function refreshCurrentPage() {
        let loader = stack.children[currentTab]
        if (loader && loader.item && typeof loader.item.refresh === "function")
            loader.item.refresh()
    }

    // Seuils, règles de calcul ou jours fériés modifiés
    Connections {
        target: preferences
        function onChanged() { root.refreshCurrentPage() }
    }

    // Messages d'information (ex. sauvegarde réussie)
    MyMessageDialog {
        id: infoDialog
        cancelable: false
    }

    // Erreurs signalées par les modèles et les gestionnaires
    MyMessageDialog {
        id: errorDialog
        title: "Erreur"
        cancelable: false
    }

    function showInfo(title, message) {
        infoDialog.title = title
        infoDialog.text = message
        infoDialog.open()
    }

    function showError(message) {
        errorDialog.text = message
        errorDialog.open()
    }

    Connections {
        target: sectionModel
        function onErrorOccurred(message) { root.showError(message) }
    }

    // Exports PDF et CSV
    Connections {
        target: printerManage
        function onErrorOccurred(message) { root.showError(message) }
        function onInfoOccurred(title, message) { root.showInfo(title, message) }
    }

    Connections {
        target: studentManager
        function onSError(error) { root.showError(error) }
    }

    MyMessageDialog {
        id: confirmDialog
        title: "Initialisation de la base de données"
        text: "La base de données des absences est introuvable."
        informativeText: "Souhaitez-vous la créer ?"
        acceptText: "Créer"
        onAccepted: databaseManager.createDatabase()
    }

    Connections {
        target: databaseManager
        function onAskUserToCreateDatabase() {
            confirmDialog.open()
        }

        function onDatabaseReady() {            
            root.isDatabaseReady = true
            console.log("Base de données prête !")
        }

        function onErrorOccurred(message) {
            root.showError(message)
        }

        function onInfoOccurred(title, message) { root.showInfo(title, message) }

        function onDatabaseClosed() {
            root.isDatabaseReady = false
            console.log("Base de données fermée")
        }
    }
}
