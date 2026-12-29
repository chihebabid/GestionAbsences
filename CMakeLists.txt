cmake_minimum_required(VERSION 3.16)

project(GestionAbsences VERSION 1.1.0 LANGUAGES CXX)
# Version affichée dans l'application et le manuel : « 1.1.0 (Community Edition) »
set(APP_VERSION_SUFFIX " (Community Edition)")
set(APP_VERSION "${PROJECT_VERSION}${APP_VERSION_SUFFIX}")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Certaines distributions, dont KDE neon, ne déclarent pas les plugins QML par défaut, ce qui
# provoque un avertissement par plugin à la configuration
set(QT_SKIP_AUTO_QML_PLUGIN_INCLUSION OFF)
find_package(Qt6 REQUIRED COMPONENTS Core Qml Quick Sql QuickControls2 PrintSupport Svg Network)


set(CMAKE_AUTORCC ON)

qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(appGestionAbsences
    main.cpp    
)

# Couleurs de l'interface (clair, sombre), partagées par toutes les pages
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(appGestionAbsences
    URI com.enhancetech.absences
    VERSION 1.0
    RESOURCES resources.qrc
    QML_FILES
        Main.qml qml/Theme.qml ui/pages/GestionSections.qml ui/pages/WelcomeInterface.qml ui/pages/GestionModules.qml ui/dialogs/AboutDialog.qml ui/components/DrawerItem.qml ui/components/Espacement.qml ui/dialogs/PopupDate.qml
        ui/components/PageDrawer.qml ui/pages/GestionEtudiants.qml ui/pages/Synthese.qml ui/pages/Statistiques.qml ui/pages/Calendrier.qml
        ui/dialogs/PreferencesDialog.qml ui/dialogs/NewYearDialog.qml ui/dialogs/StudentReportDialog.qml ui/components/ReportButton.qml
        ui/components/AlertsBanner.qml ui/components/SessionPlannerBox.qml ui/components/RollCallTable.qml
        ui/components/SessionScopeCombo.qml ui/components/TimeSpinBox.qml
        ui/dialogs/AlertsDialog.qml ui/dialogs/EditSessionDialog.qml ui/dialogs/DeleteSessionDialog.qml
        ui/dialogs/ImportStudentsDialog.qml
    # Moved sources organized in folders
    SOURCES managers/absencedatabasemanager.h managers/absencedatabasemanager.cpp
    SOURCES misc/misc.h misc/misc.cpp
    SOURCES misc/xlsxwriter.h misc/xlsxwriter.cpp
    SOURCES models/sectionmodel.h models/sectionmodel.cpp
    SOURCES models/modulemodel.h models/modulemodel.cpp
    SOURCES planner/sessionplanner.h planner/sessionplanner.cpp
    SOURCES models/absencemodel.h models/absencemodel.cpp
    SOURCES models/presencemodel.h models/presencemodel.cpp
    SOURCES managers/printermanager.h managers/printermanager.cpp
    SOURCES models/summarytablemodel.h models/summarytablemodel.cpp
    SOURCES models/studentmodel.h models/studentmodel.cpp
    SOURCES managers/studentmanager.h managers/studentmanager.cpp
    SOURCES models/studentfilterproxymodel.h models/studentfilterproxymodel.cpp
    SOURCES models/coursetypemodel.h models/coursetypemodel.cpp
    SOURCES models/sessionmodel.h models/sessionmodel.cpp
    SOURCES models/statisticsmodel.h models/statisticsmodel.cpp
    SOURCES models/agendamodel.h models/agendamodel.cpp
    SOURCES models/studentreport.h models/studentreport.cpp
    SOURCES managers/preferences.h managers/preferences.cpp
    SOURCES managers/updatechecker.h managers/updatechecker.cpp
    SOURCES planner/holidays.h planner/holidays.cpp
    SOURCES planner/icalendar.h planner/icalendar.cpp
    # Couche d'accès aux données indépendante du SGBD
    SOURCES dal/entities.h dal/repositories.h dal/datastore.h dal/datastore.cpp
    # Implémentation SQLite
    SOURCES dal/sqlite/sqliterepositories.h dal/sqlite/sqliterepositories.cpp
    SOURCES dal/sqlite/sqlitedatastore.h dal/sqlite/sqlitedatastore.cpp
)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(appGestionAbsences PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER com.enhancetech.gestionabsences
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_include_directories(appGestionAbsences PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/misc
    ${CMAKE_CURRENT_SOURCE_DIR}/models
    ${CMAKE_CURRENT_SOURCE_DIR}/managers
    ${CMAKE_CURRENT_SOURCE_DIR}/planner
    ${CMAKE_CURRENT_SOURCE_DIR}/dal
    ${CMAKE_CURRENT_SOURCE_DIR}/dal/sqlite
)

target_compile_definitions(appGestionAbsences PRIVATE "APP_VERSION=\"${APP_VERSION}\""
    # Version sans suffixe, comparée à celle du site pour les mises à jour
    "APP_VERSION_NUMBER=\"${PROJECT_VERSION}\"")

target_link_libraries(appGestionAbsences
    PRIVATE Qt6::Core Qt6::Quick Qt6::Sql Qt6::QuickControls2 Qt6::PrintSupport Qt6::Svg Qt6::Network
)


include(GNUInstallDirs)
if(UNIX AND NOT APPLE)
    # Qt est livré avec l'application, dans un dossier à part pour ne pas gêner celui du système
    set(CMAKE_INSTALL_BINDIR lib/gestion-absences/bin)
    set(CMAKE_INSTALL_LIBDIR lib/gestion-absences/lib)
    set_target_properties(appGestionAbsences PROPERTIES INSTALL_RPATH "$ORIGIN/../lib")
endif()
install(TARGETS appGestionAbsences
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Installateurs (voir packaging/README.md)
include(packaging/packaging.cmake)

# Tests automatiques (voir tests/README.md)
option(BUILD_TESTING "Compiler les tests" OFF)
if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()
