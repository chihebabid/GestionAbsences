#include "manageselectedsectionmodule.h"
#include "datastore.h"

ManageSelectedSectionModule::ManageSelectedSectionModule(QObject *parent)
    : QObject{parent}
{
    /*m_sectionsModel = new QStringListModel(this);

    // Ouvrez la base de données SQLite
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName(am::dbName);

    if (!db.open()) {
        qWarning() << "Erreur: Impossible d'ouvrir la base de données";
        return;
    }

    loadSectionsFromDatabase();*/
}

void ManageSelectedSectionModule::loadSectionsFromDatabase() {
    QStringList sections;

    for (const Section &s : dal::dataStore().sections().findAll()) {
        sections << s.nom;
    }

    m_sectionsModel->setStringList(sections);
    emit sectionsModelChanged(); // Notifie QML du changement
}

bool ManageSelectedSectionModule::insertSection(QString v) {
    return dal::dataStore().sections().insert(v);
}


