
#include "misc.h"
#include "studentmanager.h"
#include "sessionplanner.h"
#include "absencedatabasemanager.h"
#include "sectionmodel.h"
#include "modulemodel.h"
#include "coursetypemodel.h"
#include "sessionmodel.h"

#include "presencemodel.h"
#include "printermanager.h"
#include "preferences.h"
#include "updatechecker.h"

#include "summarytablemodel.h"
#include "datastore.h"
#include "sqlitedatastore.h"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QFile>
#include <QtQuickControls2/QQuickStyle>
#include <QApplication>





int main(int argc, char *argv[])
{
    /*if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
    }
    // if using org.kde.desktop, ensure we use kde style if possible
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORMTHEME")) {
        qputenv("QT_QPA_PLATFORMTHEME", "kde");
    }*/
    QApplication app(argc, argv);
    // Détermine le dossier de données (QStandardPaths::AppDataLocation)
    QCoreApplication::setOrganizationName("EnhanceTech");
    QCoreApplication::setApplicationName("GestionAbsences");
    QCoreApplication::setApplicationVersion(APP_VERSION);
    // Style Material pour tous les contrôles (onglets, cases à cocher, menus, boîtes de dialogue)
    QQuickStyle::setStyle("Material");

    // Choix du SGBD : pour en changer, fournir une autre implémentation de IDataStore
    dal::setDataStore(std::make_unique<SqliteDataStore>());

    AbsenceDatabaseManager dbManager;    
    SectionModel sectionModel;
    CourseTypeModel courseTypeModel;
    SessionModel sessionModel;
    AbsenceModel absenceModel{nullptr,&sessionModel};
    PresenceModel presenceModel;
    PrinterManager printerManage;
    SummaryTableModel summaryTableModel{};
    UpdateChecker updateChecker{APP_VERSION_NUMBER};
    auto studentManager {new StudentManager{&app}};

    // Déclaré après les modèles : détruit en premier à la fermeture, pendant que
    // les modèles utilisés par le QML existent encore (sinon plantage à la sortie)
    QQmlApplicationEngine engine;

    engine.rootContext()->setContextProperty("databaseManager", &dbManager);
    engine.rootContext()->setContextProperty("preferences", &Preferences::instance());
    engine.rootContext()->setContextProperty("sectionModel", &sectionModel);              
    engine.rootContext()->setContextProperty("courseTypeModel", &courseTypeModel);
    engine.rootContext()->setContextProperty("sessionModel", &sessionModel);
    engine.rootContext()->setContextProperty("absenceModel", &absenceModel);
    engine.rootContext()->setContextProperty("presenceModel", &presenceModel);
    engine.rootContext()->setContextProperty("printerManage", &printerManage);
    engine.rootContext()->setContextProperty("summaryTableModel", &summaryTableModel);
    engine.rootContext()->setContextProperty("studentManager", studentManager);
    engine.rootContext()->setContextProperty("updateChecker", &updateChecker);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    QObject::connect(&dbManager,&AbsenceDatabaseManager::databaseReady,&sectionModel,&SectionModel::loadSections);
    QObject::connect(&dbManager,&AbsenceDatabaseManager::databaseReady,&courseTypeModel,&CourseTypeModel::load);
    // Les filtres de la base précédente ne s'appliquent plus
    QObject::connect(&dbManager,&AbsenceDatabaseManager::databaseReady,&sessionModel,&SessionModel::clear);
    QObject::connect(&dbManager,&AbsenceDatabaseManager::databaseReady,&presenceModel,&PresenceModel::loadFromDatabase);
    // Vider les listes qui dépendent d'une sélection faite dans la base précédente
    QObject::connect(&dbManager,&AbsenceDatabaseManager::databaseReady,&absenceModel,[&absenceModel]() {
        absenceModel.loadEtudiantsForSeance(-1);
    });
    QObject::connect(&dbManager,&AbsenceDatabaseManager::databaseReady,&summaryTableModel,[&summaryTableModel]() {
        summaryTableModel.loadAbsencesListForModule(-1, {});
    });
    QObject::connect(&dbManager,&AbsenceDatabaseManager::databaseReady,studentManager,[studentManager]() {
        studentManager->fetchForSection(-1);
    });
    // Base fermée : ne rien garder de ses données (les pages sont recréées à la prochaine ouverture)
    QObject::connect(&dbManager,&AbsenceDatabaseManager::databaseClosed,&sectionModel,&SectionModel::clear);
    QObject::connect(&dbManager,&AbsenceDatabaseManager::databaseClosed,&sessionModel,&SessionModel::clear);
    QObject::connect(&dbManager,&AbsenceDatabaseManager::databaseClosed,&summaryTableModel,[&summaryTableModel]() {
        summaryTableModel.loadAbsencesListForModule(-1, {});
    });
    QObject::connect(&dbManager,&AbsenceDatabaseManager::databaseClosed,studentManager,[studentManager]() {
        studentManager->mModel()->setStudents({});
    });

    // Chargé après les connexions ci-dessus : à l'ouverture d'une base, les modèles sont
    // rechargés avant que Main.qml (son propre onDatabaseReady) ne crée les pages
    engine.loadFromModule("com.enhancetech.absences", "Main");
    dbManager.initialize();

    // Impression les absences pour une séance
    QObject::connect(&printerManage,&PrinterManager::s_printAbsence, [&absenceModel,&printerManage]() {
        printerManage.setModel(&absenceModel);
        printerManage.imprimerAbsenceSeance();
    });

    // Exporter la synthèse au format CSV
    QObject::connect(&printerManage,&PrinterManager::s_exportCsv, [&summaryTableModel,&printerManage]() {
        printerManage.setModel(&summaryTableModel);
        printerManage.exporterSyntheseCsv();
    });

    // Imprimer les absences pour l'ensemble des séances
    QObject::connect(&printerManage,&PrinterManager::s_printSynthese, [&summaryTableModel,&printerManage]() {
        printerManage.setModel(&summaryTableModel);
        printerManage.imprimerSynthese();
    });
    return app.exec();
}
