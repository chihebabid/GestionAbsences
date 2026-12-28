#ifndef SQLITEREPOSITORIES_H
#define SQLITEREPOSITORIES_H
#include "repositories.h"
#include <QSqlQuery>
#include <functional>

/*
 * Implémentation SQLite des dépôts définis dans dal/repositories.h
 */

// État partagé par les dépôts SQLite d'une même base
struct SqliteContext {
    QString lastError;
    bool inTransaction {false};
};

// Exécute work dans une transaction ; dans une transaction en cours, c'est elle qui valide
bool sqliteTransaction(SqliteContext &ctx, const std::function<bool()> &work);

// Base commune : exécution des requêtes et mémorisation de la dernière erreur
class SqliteRepository {
public:
    explicit SqliteRepository(SqliteContext &ctx) : m_ctx{ctx} {}
protected:
    bool exec(QSqlQuery &query, const char *context) const;
    SqliteContext &m_ctx;
};

class SqliteSectionRepository : public ISectionRepository, protected SqliteRepository {
public:
    using SqliteRepository::SqliteRepository;
    QList<Section> findAll() override;
    bool insert(const QString &nom) override;
    bool rename(int sectionId, const QString &nom) override;
    bool remove(int sectionId) override;
};

class SqliteModuleRepository : public IModuleRepository, protected SqliteRepository {
public:
    using SqliteRepository::SqliteRepository;
    QList<Module> findBySection(int sectionId, int semestre) override;
    bool addToSection(const QString &nom, int sectionId, int anneeId, int semestre) override;
    bool remove(int moduleId) override;
    bool rename(int moduleId, const QString &nom) override;
    int findSectionId(int moduleId) override;
    std::optional<am::Info_t> findInfo(int moduleId) override;
};

class SqliteCourseTypeRepository : public ICourseTypeRepository, protected SqliteRepository {
public:
    using SqliteRepository::SqliteRepository;
    QList<CourseType> findAll() override;
    QList<CourseType> findAllForModule(int moduleId) override;
    QStringList findLabels(const QList<int> &typeIds) override;
};

class SqlitePresenceRepository : public IPresenceRepository, protected SqliteRepository {
public:
    using SqliteRepository::SqliteRepository;
    QList<Presence> findAll() override;
};

class SqliteStudentRepository : public IStudentRepository, protected SqliteRepository {
public:
    using SqliteRepository::SqliteRepository;
    QList<StudentRecord> findBySection(int sectionId) override;
    QList<StudentRecord> findByModule(int moduleId) override;
    std::optional<StudentRecord> find(int studentId) override;
    bool insert(const StudentRecord &student, int sectionId) override;
    bool update(int studentId, StudentField field, const QString &value) override;
    bool remove(int studentId) override;
};

class SqliteSessionRepository : public ISessionRepository, protected SqliteRepository {
public:
    using SqliteRepository::SqliteRepository;
    QList<Session> find(const SessionFilter &filter) override;
    int insert(int moduleId, int typeId, const QDate &date, const QString &startTime, int duration, int serieId = -1) override;
    int nextSerieId() override;
    bool remove(int sessionId) override;
    bool reschedule(int sessionId, const QDate &date, const QString &startTime, int duration) override;
    int count(int moduleId, const QList<int> &typeIds, const QDate &until = {}, bool onlyMarked = false) override;
};

class SqliteAbsenceRepository : public IAbsenceRepository, protected SqliteRepository {
public:
    using SqliteRepository::SqliteRepository;
    QList<am::Etudiant> findBySession(int sessionId) override;
    bool insert(int sessionId, int studentId, int presenceId) override;
    int insertMissing(int sessionId) override;
    bool setPresence(int absenceId, int presenceId) override;
    int setPresenceForSession(int sessionId, int presenceId, int fromPresenceId) override;
    QList<StudentAbsence> summarize(int moduleId, const QList<int> &typeIds, const QDate &until) override;
    QList<AbsenceDetail> findDetails(int studentId, int moduleId, const QList<int> &typeIds, const QDate &until) override;
    QList<AbsenceDetail> findDetailsForStudent(int studentId, int semestre, const QDate &until) override;
    QList<PresenceCount> countByPresence(int studentId, int moduleId, const QList<int> &typeIds, const QDate &until) override;
    bool setNote(int absenceId, const QString &note) override;
};

class SqliteStatisticsRepository : public IStatisticsRepository, protected SqliteRepository {
public:
    using SqliteRepository::SqliteRepository;
    QList<StatRow> byModule(int sectionId, int semestre, const QDate &until) override;
    QList<StatRow> bySection(int semestre, const QDate &until) override;
    QList<StatRow> bySession(int sectionId, int semestre, int moduleId, const QDate &until) override;
    QList<StatRow> byStudent(int sectionId, int semestre, int moduleId, const QDate &until) override;
    QList<StatRow> byModuleForStudent(int studentId, int semestre, const QDate &until) override;
    QList<StudentModuleTally> byStudentAndModule(const QDate &until) override;
private:
    // Exécute une requête dont les colonnes sont : id, libellé, détail, séances effectuées,
    // planifiées, étudiants, le décompte des états (voir tallyColumns()), puis les séances passées
    QList<StatRow> fetch(const QString &request, const QVariantList &values);
};

#endif // SQLITEREPOSITORIES_H
