find_package(Qt6 REQUIRED COMPONENTS Test)

# Code C++ de l'application, sans main.cpp ni QML. La liste vient de la cible de l'application :
# un nouveau fichier source est pris en compte sans rien changer ici
get_target_property(app_sources appGestionAbsences SOURCES)
set(core_sources)
foreach(source IN LISTS app_sources)
    get_filename_component(path "${source}" ABSOLUTE BASE_DIR ${PROJECT_SOURCE_DIR})
    file(RELATIVE_PATH relative ${PROJECT_SOURCE_DIR} "${path}")
    if(relative MATCHES "^(dal|managers|misc|models|planner)/.*\\.(h|cpp)$")
        list(APPEND core_sources "${path}")
    endif()
endforeach()

add_library(absencesCore STATIC ${core_sources})
get_target_property(core_includes appGestionAbsences INCLUDE_DIRECTORIES)
target_include_directories(absencesCore PUBLIC ${core_includes})
target_link_libraries(absencesCore PUBLIC
    Qt6::Core Qt6::Quick Qt6::Sql Qt6::QuickControls2 Qt6::PrintSupport Qt6::Svg Qt6::Network)

function(add_absences_test name)
    qt_add_executable(${name} ${name}.cpp testenvironment.h)
    target_link_libraries(${name} PRIVATE absencesCore Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES TIMEOUT 120)
    if(NOT WIN32)
        # Sans écran (serveur, intégration continue)
        set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()
endfunction()

add_absences_test(tst_database)
add_absences_test(tst_planning)
add_absences_test(tst_rates)
add_absences_test(tst_exchange)
add_absences_test(tst_years)
add_absences_test(tst_update)

# Démarrage de la véritable application. Sous Linux seulement : c'est le seul système où son dossier
# de données peut être redirigé de l'extérieur
if(UNIX AND NOT APPLE)
    add_absences_test(tst_startup)
    add_dependencies(tst_startup appGestionAbsences)
    target_compile_definitions(tst_startup PRIVATE "APP_PATH=\"$<TARGET_FILE:appGestionAbsences>\"")
endif()
