#ifndef REPOSITORIES_H
#define REPOSITORIES_H
#include "entities.h"
#include "misc.h"
#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>
#include <functional>
#include <optional>

/*
 * Interfaces d'accès aux données, indépendantes du SGBD.
 * Pour intégrer un nouveau SGBD (SQL ou NoSQL), il faut dériver chacune de ces
 * interfaces, implémenter les requêtes correspondantes, puis fournir un
 * IDataStore qui les regroupe (voir dal/sqlite pour l'implémentation SQLite).
 *
 * Les lectures renvoient une liste vide en cas d'erreur ; les écritures
 * renvoient false. Le détail est disponible via IDataStore::lastError().
 */

// Cycle de vie de la base (création, ouverture)
class IDatabaseConnection {
public:
    virtual ~IDatabaseConnection() = default;
    // Suffixe ajouté au nom de la base (".db" pour SQLite, vide pour un serveur)
    virtual QString nameSuffix() const = 0;
    // Nom complet de la base à son emplacement par défaut, à partir de son nom de base
    virtual QString defaultName(const QString &baseName) = 0;
    virtual bool exists(const QString &name) const = 0;
    virtual bool open(const QString &name) = 0;
    // Crée la base (schéma + données initiales) et l'ouvre
    virtual bool create(const QString &name) = 0;
    // Supprime une base fermée (création abandonnée)
    virtual bool drop(const QString &name) = 0;
    // Copie cohérente de la base ouverte vers target, remplacé s'il existe
    virtual bool backup(const QString &target) = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;
};

class ISectionRepository {
public:
    virtual ~ISectionRepository() = default;
    virtual QList<Section> findAll() = 0;
    virtual bool insert(const QString &nom) = 0;
    virtual bool rename(int sectionId, const QString &nom) = 0;
    virtual bool remove(int sectionId) = 0;
};

class IModuleRepository {
public:
    virtual ~IModuleRepository() = default;
    virtual QList<Module> findBySection(int sectionId, int semestre) = 0;
    // Crée le module s'il n'existe pas, puis l'associe à la section
    virtual bool addToSection(const QString &nom, int sectionId, int anneeId, int semestre) = 0;
    // Supprime le module et ses associations aux sections
    virtual bool remove(int moduleId) = 0;
    virtual bool rename(int moduleId, const QString &nom) = 0;
    // Section associée au module, -1 si aucune
    virtual int findSectionId(int moduleId) = 0;
    virtual std::optional<am::Info_t> findInfo(int moduleId) = 0;
};

class ICourseTypeRepository {
public:
    virtual ~ICourseTypeRepository() = default;
    virtual QList<CourseType> findAll() = 0;
    // Tous les types, avec hasSessions renseigné pour le module donné
    virtual QList<CourseType> findAllForModule(int moduleId) = 0;
    virtual QStringList findLabels(const QList<int> &typeIds) = 0;
};

class IPresenceRepository {
public:
    virtual ~IPresenceRepository() = default;
    virtual QList<Presence> findAll() = 0;
};

class IStudentRepository {
public:
    virtual ~IStudentRepository() = default;
    virtual QList<StudentRecord> findBySection(int sectionId) = 0;
    virtual QList<StudentRecord> findByModule(int moduleId) = 0;
    // Étudiant et nom de sa section
    virtual std::optional<StudentRecord> find(int studentId) = 0;
    virtual bool insert(const StudentRecord &student, int sectionId) = 0;
    virtual bool update(int studentId, StudentField field, const QString &value) = 0;
    // Supprime l'étudiant et ses absences
    virtual bool remove(int studentId) = 0;
};

class ISessionRepository {
public:
    virtual ~ISessionRepository() = default;
    // Séances répondant au filtre, triées par date
    virtual QList<Session> find(const SessionFilter &filter) = 0;
    // Renvoie l'identifiant de la séance créée, -1 en cas d'erreur
    // serieId : série dont fait partie la séance (-1 : aucune), voir nextSerieId()
    virtual int insert(int moduleId, int typeId, const QDate &date, const QString &startTime, int duration, int serieId = -1) = 0;
    // Identifiant libre pour une nouvelle série, -1 en cas d'erreur
    virtual int nextSerieId() = 0;
    // Supprime la séance et les absences associées
    virtual bool remove(int sessionId) = 0;
    // Reprogramme la séance (date, heure de début, durée)
    virtual bool reschedule(int sessionId, const QDate &date, const QString &startTime, int duration) = 0;
    // Nombre de séances du module pour les types donnés (jusqu'à until si valide)
    // onlyMarked : seules les séances dont l'appel a été fait (au moins une présence saisie)
    virtual int count(int moduleId, const QList<int> &typeIds, const QDate &until = {}, bool onlyMarked = false) = 0;
};

class IAbsenceRepository {
public:
    virtual ~IAbsenceRepository() = default;
    virtual QList<am::Etudiant> findBySession(int sessionId) = 0;
    virtual bool insert(int sessionId, int studentId, int presenceId) = 0;
    // Crée une absence non marquée pour chaque étudiant de la section qui n'en a pas encore
    // (étudiants inscrits après la planification). Renvoie le nombre créé, -1 en cas d'erreur
    virtual int insertMissing(int sessionId) = 0;
    virtual bool setPresence(int absenceId, int presenceId) = 0;
    // Affecte presenceId aux absences de la séance dont l'état vaut fromPresenceId (-1 : toutes).
    // Renvoie le nombre d'absences modifiées, -1 en cas d'erreur
    virtual int setPresenceForSession(int sessionId, int presenceId, int fromPresenceId) = 0;
    // Étudiants de la section du module avec leurs absences (non justifiées / justifiées)
    // pour les séances des types donnés, jusqu'à until
    virtual QList<StudentAbsence> summarize(int moduleId, const QList<int> &typeIds, const QDate &until) = 0;
    // Absences, retards et absences justifiées de l'étudiant (mêmes critères), triés par date
    virtual QList<AbsenceDetail> findDetails(int studentId, int moduleId, const QList<int> &typeIds, const QDate &until) = 0;
    // Mêmes états, pour tous les modules de la section de l'étudiant pendant le semestre
    virtual QList<AbsenceDetail> findDetailsForStudent(int studentId, int semestre, const QDate &until) = 0;
    // Répartition des séances passées de l'étudiant par état de présence (y compris non marqué)
    virtual QList<PresenceCount> countByPresence(int studentId, int moduleId, const QList<int> &typeIds, const QDate &until) = 0;
    virtual bool setNote(int absenceId, const QString &note) = 0;
};

// Fabrique abstraite : regroupe la connexion et les dépôts d'un SGBD
// Statistiques de présence sur les séances passées (jusqu'à until inclus)
class IStatisticsRepository {
public:
    virtual ~IStatisticsRepository() = default;
    // Par module de la section, pour le semestre
    virtual QList<StatRow> byModule(int sectionId, int semestre, const QDate &until) = 0;
    // Par section, pour le semestre
    virtual QList<StatRow> bySection(int semestre, const QDate &until) = 0;
    // Par séance, dans l'ordre chronologique (moduleId -1 : tous les modules de la section)
    virtual QList<StatRow> bySession(int sectionId, int semestre, int moduleId, const QDate &until) = 0;
    // Par étudiant de la section (moduleId -1 : tous les modules de la section)
    virtual QList<StatRow> byStudent(int sectionId, int semestre, int moduleId, const QDate &until) = 0;
    // Pour un étudiant, par module de sa section pour le semestre
    virtual QList<StatRow> byModuleForStudent(int studentId, int semestre, const QDate &until) = 0;
    // Étudiants ayant au moins une absence ou un retard, par module (toutes sections)
    virtual QList<StudentModuleTally> byStudentAndModule(const QDate &until) = 0;
};

class IDataStore {
public:
    virtual ~IDataStore() = default;
    virtual IDatabaseConnection &connection() = 0;
    virtual ISectionRepository &sections() = 0;
    virtual IModuleRepository &modules() = 0;
    virtual ICourseTypeRepository &courseTypes() = 0;
    virtual IPresenceRepository &presences() = 0;
    virtual IStudentRepository &students() = 0;
    virtual ISessionRepository &sessions() = 0;
    virtual IAbsenceRepository &absences() = 0;
    virtual IStatisticsRepository &statistics() = 0;
    // Exécute work de façon atomique : validé si work renvoie true, annulé sinon
    virtual bool transaction(const std::function<bool()> &work) = 0;
    // Erreur de la dernière opération, vide si elle a réussi
    virtual QString lastError() const = 0;
};

#endif // REPOSITORIES_H
