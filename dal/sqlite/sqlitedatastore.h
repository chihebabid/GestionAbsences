#ifndef SQLITEDATASTORE_H
#define SQLITEDATASTORE_H
#include "repositories.h"
#include "sqliterepositories.h"
#include <QSqlDatabase>

// Connexion SQLite : un fichier par année universitaire
class SqliteConnection : public IDatabaseConnection {
public:
    QString nameSuffix() const override;
    bool exists(const QString &name) const override;
    bool open(const QString &name) override;
    bool create(const QString &name) override;
    void close() override;
    bool isOpen() const override;
private:
    void createSchema();
    QSqlDatabase m_db;
};

// Regroupe la connexion et les dépôts SQLite
class SqliteDataStore : public IDataStore {
public:
    SqliteDataStore();
    IDatabaseConnection &connection() override { return m_connection; }
    ISectionRepository &sections() override { return m_sections; }
    IModuleRepository &modules() override { return m_modules; }
    ICourseTypeRepository &courseTypes() override { return m_courseTypes; }
    IPresenceRepository &presences() override { return m_presences; }
    IStudentRepository &students() override { return m_students; }
    ISessionRepository &sessions() override { return m_sessions; }
    IAbsenceRepository &absences() override { return m_absences; }
    QString lastError() const override { return m_lastError; }
private:
    QString m_lastError;
    SqliteConnection m_connection;
    SqliteSectionRepository m_sections;
    SqliteModuleRepository m_modules;
    SqliteCourseTypeRepository m_courseTypes;
    SqlitePresenceRepository m_presences;
    SqliteStudentRepository m_students;
    SqliteSessionRepository m_sessions;
    SqliteAbsenceRepository m_absences;
};

#endif // SQLITEDATASTORE_H
