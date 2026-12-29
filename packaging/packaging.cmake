# Installateurs créés par CPack : NSIS (Windows), DMG (macOS) et DEB (Linux).
# Les bibliothèques et modules QML de Qt sont copiés avec l'application.

set(PACKAGING_DIR ${CMAKE_CURRENT_LIST_DIR})

if(WIN32)
    # Icône de l'exécutable
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/icon.rc "IDI_ICON1 ICON \"${PACKAGING_DIR}/gestion-absences.ico\"\n")
    target_sources(appGestionAbsences PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/icon.rc)
    # Bibliothèques du compilateur, à côté de l'exécutable
    include(InstallRequiredSystemLibraries)
    # Sans les compilateurs de shaders (présents dans Windows) ni le rendu OpenGL logiciel : inutiles
    set(deploy_options DEPLOY_TOOL_OPTIONS --no-opengl-sw --no-system-d3d-compiler --no-system-dxc-compiler)
    if(MSVC)
        # Déjà copiées ci-dessus ; celles de MinGW le sont par l'outil de Qt
        list(APPEND deploy_options --no-compiler-runtime)
    endif()
    set(licence_dir licences)
elseif(APPLE)
    target_sources(appGestionAbsences PRIVATE ${PACKAGING_DIR}/gestion-absences.icns)
    set_source_files_properties(${PACKAGING_DIR}/gestion-absences.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(appGestionAbsences PROPERTIES MACOSX_BUNDLE_ICON_FILE gestion-absences.icns)
    set(licence_dir appGestionAbsences.app/Contents/Resources/licences)
else()
    # Commande, entrée du menu et icône
    file(CREATE_LINK ../lib/gestion-absences/bin/appGestionAbsences
        ${CMAKE_CURRENT_BINARY_DIR}/gestion-absences SYMBOLIC)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/gestion-absences DESTINATION bin)
    install(FILES ${PACKAGING_DIR}/gestion-absences.desktop DESTINATION share/applications)
    install(FILES ${PACKAGING_DIR}/gestion-absences.png DESTINATION share/icons/hicolor/256x256/apps)
    install(FILES ${PACKAGING_DIR}/copyright DESTINATION share/doc/gestion-absences)
    set(licence_dir share/doc/gestion-absences/licences)
    # Dossiers où le script de déploiement de Qt place ses fichiers
    install(CODE "
        set(QT_DEPLOY_BIN_DIR lib/gestion-absences/bin)
        set(QT_DEPLOY_LIB_DIR lib/gestion-absences/lib)
        set(QT_DEPLOY_PLUGINS_DIR lib/gestion-absences/plugins)
        set(QT_DEPLOY_QML_DIR lib/gestion-absences/qml)
    ")
endif()

# Licences de l'application, de Qt et des autres composants (créées par licences.py).
# Avant le déploiement de Qt, qui signe le contenu de l'application sous macOS
install(FILES ${PROJECT_SOURCE_DIR}/LICENSE DESTINATION ${licence_dir})
install(DIRECTORY ${PACKAGING_DIR}/licences/ DESTINATION ${licence_dir})

# Qt : bibliothèques, plugins et modules QML utilisés
qt_generate_deploy_qml_app_script(
    TARGET appGestionAbsences
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
    # L'application ne charge pas les traductions de Qt
    NO_TRANSLATIONS
    ${deploy_options}
)
install(SCRIPT ${deploy_script})

set(CPACK_PACKAGE_NAME "GestionAbsences")
set(CPACK_PACKAGE_VENDOR "EnhanceTech")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Planification des séances et gestion des absences des étudiants")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/chihebabid/GestionAbsences")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "GestionAbsences")
set(CPACK_PACKAGE_EXECUTABLES appGestionAbsences "Gestion des absences")
set(CPACK_VERBATIM_VARIABLES ON)

if(WIN32)
    set(CPACK_GENERATOR NSIS)
    set(CPACK_PACKAGE_FILE_NAME "GestionAbsences-${PROJECT_VERSION}-windows-x64")
    set(CPACK_RESOURCE_FILE_LICENSE ${PROJECT_SOURCE_DIR}/LICENSE)
    set(CPACK_NSIS_DISPLAY_NAME "Gestion des absences")
    set(CPACK_NSIS_PACKAGE_NAME "Gestion des absences")
    set(CPACK_NSIS_MUI_ICON ${PACKAGING_DIR}/gestion-absences.ico)
    set(CPACK_NSIS_MUI_UNIICON ${PACKAGING_DIR}/gestion-absences.ico)
    set(CPACK_NSIS_INSTALLED_ICON_NAME bin/appGestionAbsences.exe)
    set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
elseif(APPLE)
    set(CPACK_GENERATOR DragNDrop)
    set(CPACK_PACKAGE_FILE_NAME "GestionAbsences-${PROJECT_VERSION}-macos")
else()
    set(CPACK_GENERATOR DEB)
    set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
    set(CPACK_STRIP_FILES ON)
    set(CPACK_DEBIAN_FILE_NAME "gestion-absences_${PROJECT_VERSION}_amd64.deb")
    set(CPACK_DEBIAN_PACKAGE_NAME gestion-absences)
    # Champ obligatoire du format ; aucune adresse personnelle
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "EnhanceTech <noreply@github.com>")
    set(CPACK_DEBIAN_PACKAGE_SECTION education)
    # Dépendances du système déduites des binaires, hors bibliothèques livrées avec l'application
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS_PRIVATE_DIRS
        ${CMAKE_BINARY_DIR}/_CPack_Packages/Linux/DEB/GestionAbsences-${PROJECT_VERSION}-Linux/usr/lib/gestion-absences/lib)
    # Connexion HTTPS, pour la recherche de mises à jour : chargé à l'exécution, donc non détecté ci-dessus
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "libssl3 | libssl3t64, ca-certificates")
    set(CPACK_PACKAGE_FILE_NAME "GestionAbsences-${PROJECT_VERSION}-Linux")
endif()
include(CPack)
