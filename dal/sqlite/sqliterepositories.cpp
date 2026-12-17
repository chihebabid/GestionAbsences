#include "sqliterepositories.h"
#include <QSqlDatabase>
#include <QSqlError>
#include <QVariant>
#include <QDebug>

namespace {
    constexpr auto c_dateFormat {"yyyy-MM-dd"};

    // Filtre "AND <column> IN (?, ?, ...)" ; les valeurs sont liées par bindTypeIds()
    QString typeFilter(const QString &column, const QList<int> &typeIds) {
        QStringList placeholders;
        for (qsizetype i{}; i < typeIds.size(); ++i)
            placeholders << "?";
        return QString(" AND %1 IN (%2)").arg(column, placeholders.join(", "));
    }

    void bindTypeIds(QSqlQuery &query, const QList<int> &typeIds) {
        for (const int id : typeIds)
            query.addBindValue(id);
    }
}

bool SqliteRepository::exec(QSqlQuery &query, const char *context) const {
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        qWarning() << context << query.lastError();
        return false;
    }
    m_lastError.clear();
    return true;
}

bool SqliteRepository::execInTransaction(const QStringList &statements, int id, const char *context) const {
    QSqlDatabase db {QSqlDatabase::database()};
    if (!db.transaction()) {
        m_lastError = db.lastError().text();
        qWarning() << context << db.lastError();
        return false;
    }
    for (const QString &stmt : statements) {
        QSqlQuery query;
        query.prepare(stmt);
        query.addBindValue(id);
        if (!exec(query, context)) {
            db.rollback();
            return false;
        }
    }
    if (!db.commit()) {
        m_lastError = db.lastError().text();
        qWarning() << context << db.lastError();
        db.rollback();
        return false;
    }
    return true;
}

// ---------------------------------------------------------------- Section

QList<Section> SqliteSectionRepository::findAll() {
    QList<Section> sections;
    QSqlQuery query;
    query.prepare("SELECT id, nom FROM section");
    if (!exec(query, "Erreur lecture sections:"))
        return sections;
    while (query.next()) {
        sections.append(Section{query.value(0).toInt(), query.value(1).toString(), false});
    }
    return sections;
}

bool SqliteSectionRepository::insert(const QString &nom) {
    QSqlQuery query;
    query.prepare("INSERT INTO section (nom) VALUES (?)");
    query.addBindValue(nom);
    return exec(query, "Erreur insertSection:");
}

bool SqliteSectionRepository::rename(int sectionId, const QString &nom) {
    QSqlQuery query;
    query.prepare("UPDATE section SET nom = ? WHERE id = ?");
    query.addBindValue(nom);
    query.addBindValue(sectionId);
    return exec(query, "Erreur updateSection:");
}

bool SqliteSectionRepository::remove(int sectionId) {
    QSqlQuery query;
    query.prepare("DELETE FROM section WHERE id = ?");
    query.addBindValue(sectionId);
    return exec(query, "Erreur delete:");
}

// ---------------------------------------------------------------- Module

QList<Module> SqliteModuleRepository::findBySection(int sectionId, int semestre) {
    QList<Module> modules;
    QSqlQuery query;
    query.prepare(R"(
        SELECT m.id, m.nom
        FROM module m
        JOIN section_module sm ON sm.module_id = m.id
        WHERE sm.section_id = ? and sm.semestre = ?
    )");
    query.addBindValue(sectionId);
    query.addBindValue(semestre);
    if (!exec(query, "Erreur requête modules:"))
        return modules;
    while (query.next()) {
        modules.append(Module{query.value(0).toInt(), query.value(1).toString(), false});
    }
    return modules;
}

bool SqliteModuleRepository::addToSection(const QString &nom, int sectionId, int anneeId, int semestre) {
    int moduleId {-1};
    QSqlQuery query;
    query.prepare("SELECT id FROM module WHERE nom = ?");
    query.addBindValue(nom);

    if (exec(query, "Erreur recherche module :") && query.next()) {
        moduleId = query.value(0).toInt();
    } else {
        // Insérer le module
        query.prepare("INSERT INTO module (nom) VALUES (?)");
        query.addBindValue(nom);
        if (!exec(query, "Erreur insertion module :"))
            return false;
        moduleId = query.lastInsertId().toInt();
    }

    query.prepare(R"(
        INSERT INTO section_module (section_id, module_id, annee_id, semestre)
        VALUES (?, ?, ?, ?)
    )");
    query.addBindValue(sectionId);
    query.addBindValue(moduleId);
    query.addBindValue(anneeId);
    query.addBindValue(semestre);
    return exec(query, "Erreur insertion section_module :");
}

bool SqliteModuleRepository::remove(int moduleId) {
    QSqlQuery query;
    query.prepare("DELETE FROM section_module WHERE module_id = ?");
    query.addBindValue(moduleId);
    exec(query, "Erreur delete in section_module:");

    query.prepare("DELETE FROM module WHERE id = ?");
    query.addBindValue(moduleId);
    return exec(query, "Erreur delete:");
}

bool SqliteModuleRepository::rename(int moduleId, const QString &nom) {
    QSqlQuery query;
    query.prepare("UPDATE module SET nom = ? WHERE id = ?");
    query.addBindValue(nom);
    query.addBindValue(moduleId);
    return exec(query, "Erreur updateModule:");
}

int SqliteModuleRepository::findSectionId(int moduleId) {
    QSqlQuery query;
    query.prepare(R"(
        SELECT section_id
        FROM section_module
        WHERE module_id = ?
        LIMIT 1
    )");
    query.addBindValue(moduleId);
    if (exec(query, "Impossible de trouver la section associée au module:") && query.next())
        return query.value(0).toInt();
    return -1;
}

std::optional<am::Info_t> SqliteModuleRepository::findInfo(int moduleId) {
    QSqlQuery query;
    query.prepare(R"(
                select sm.semestre,se.nom,mo.nom from section_module sm
                join section se on sm.section_id=se.id
                join module mo on sm.module_id=mo.id
                where sm.module_id=? )");
    query.addBindValue(moduleId);
    if (!exec(query, "Erreur chargement infos :") || !query.next())
        return std::nullopt;
    am::Info_t info;
    info.semestre = query.value(0).toInt();
    info.section = query.value(1).toString();
    info.module = query.value(2).toString();
    return info;
}

// ---------------------------------------------------------------- Type de cours

QList<CourseType> SqliteCourseTypeRepository::findAll() {
    QList<CourseType> types;
    QSqlQuery query;
    query.prepare("SELECT id, libelle FROM type_cours");
    if (!exec(query, "Erreur de lecture type_cours:"))
        return types;
    while (query.next()) {
        types.append(CourseType{query.value(0).toInt(), query.value(1).toString(), false});
    }
    return types;
}

QList<CourseType> SqliteCourseTypeRepository::findAllForModule(int moduleId) {
    QList<CourseType> types;
    QSqlQuery query;
    // Vérifie s'il y a des séances planifiées pour chaque type dans le module donné
    query.prepare(R"(
        SELECT t.id, t.libelle,
               EXISTS(SELECT 1 FROM seance s WHERE s.module_id = ? AND s.type_id = t.id)
        FROM type_cours t
    )");
    query.addBindValue(moduleId);
    if (!exec(query, "Erreur de lecture type_cours:"))
        return types;
    while (query.next()) {
        types.append(CourseType{query.value(0).toInt(), query.value(1).toString(), query.value(2).toBool()});
    }
    return types;
}

QStringList SqliteCourseTypeRepository::findLabels(const QList<int> &typeIds) {
    QStringList labels;
    if (typeIds.isEmpty())
        return labels;
    QSqlQuery query;
    query.prepare("SELECT libelle FROM type_cours WHERE 1" + typeFilter("id", typeIds));
    bindTypeIds(query, typeIds);
    if (!exec(query, "Erreur requête type cours :"))
        return labels;
    while (query.next()) {
        labels << query.value(0).toString();
    }
    return labels;
}

// ---------------------------------------------------------------- Présence

QList<Presence> SqlitePresenceRepository::findAll() {
    QList<Presence> presences;
    QSqlQuery query;
    query.prepare("SELECT id, nom FROM presence");
    if (!exec(query, "Erreur lecture presence:"))
        return presences;
    while (query.next()) {
        presences.append(Presence{query.value(0).toInt(), query.value(1).toString()});
    }
    return presences;
}

// ---------------------------------------------------------------- Étudiant

QList<StudentRecord> SqliteStudentRepository::findBySection(int sectionId) {
    QList<StudentRecord> students;
    QSqlQuery query;
    query.prepare(R"(
        SELECT id,inscri,nom, prenom,mail
        FROM etudiant
        WHERE section_id = ? )");
    query.addBindValue(sectionId);
    if (!exec(query, "Erreur requête étudiants:"))
        return students;
    while (query.next()) {
        StudentRecord e;
        e.id = query.value(0).toInt();
        e.inscri = query.value(1).toString();
        e.lastName = query.value(2).toString();
        e.firstName = query.value(3).toString();
        e.mail = query.value(4).toString();
        students.append(e);
    }
    return students;
}

QList<StudentRecord> SqliteStudentRepository::findByModule(int moduleId) {
    QList<StudentRecord> students;
    QSqlQuery query;
    query.prepare(R"(
        SELECT e.id,e.inscri, e.nom, e.prenom, e.mail
        FROM etudiant e
        JOIN section_module sm ON sm.section_id = e.section_id where sm.module_id=?
    )");
    query.addBindValue(moduleId);
    if (!exec(query, "Erreur chargement etudiants :"))
        return students;
    while (query.next()) {
        StudentRecord e;
        e.id = query.value(0).toInt();
        e.inscri = query.value(1).toString();
        e.lastName = query.value(2).toString();
        e.firstName = query.value(3).toString();
        e.mail = query.value(4).toString();
        students.append(e);
    }
    return students;
}

bool SqliteStudentRepository::insert(const StudentRecord &student, int sectionId) {
    QSqlQuery query;
    query.prepare("INSERT INTO etudiant (inscri,nom,prenom,mail,section_id) VALUES (?,?,?,?,?)");
    query.addBindValue(student.inscri);
    query.addBindValue(student.lastName);
    query.addBindValue(student.firstName);
    query.addBindValue(student.mail);
    query.addBindValue(sectionId);
    return exec(query, "Erreur insert étudiant:");
}

bool SqliteStudentRepository::update(int studentId, StudentField field, const QString &value) {
    QString fieldName;
    switch (field) {
    case StudentField::Inscri:    fieldName = "inscri"; break;
    case StudentField::LastName:  fieldName = "nom"; break;
    case StudentField::FirstName: fieldName = "prenom"; break;
    case StudentField::Mail:      fieldName = "mail"; break;
    }
    QSqlQuery query;
    query.prepare(QString("UPDATE etudiant SET %1 = ? WHERE id = ?").arg(fieldName));
    query.addBindValue(value);
    query.addBindValue(studentId);
    return exec(query, "Erreur update étudiant:");
}

bool SqliteStudentRepository::remove(int studentId) {
    return execInTransaction({
        "DELETE FROM absence WHERE etudiant_id = ?",
        "DELETE FROM etudiant WHERE id = ?"
    }, studentId, "Erreur suppression étudiant:");
}

// ---------------------------------------------------------------- Séance

QList<Session> SqliteSessionRepository::findFrom(const QDate &from) {
    QList<Session> sessions;
    QSqlQuery query;
    query.prepare(QString(R"(
    SELECT
    section.nom AS section_nom,
    module.nom AS module_nom,
    seance.date,
    seance.heure_debut,
    seance.duree,
    seance.id,
    type_cours.libelle
    FROM seance
    JOIN type_cours ON seance.type_id = type_cours.id
    JOIN module ON seance.module_id = module.id
    JOIN section_module ON section_module.module_id = module.id
    JOIN section ON section.id = section_module.section_id
    %1
    ORDER BY seance.date ASC
    )").arg(from.isValid() ? "WHERE seance.date >= ?" : ""));
    if (from.isValid())
        query.addBindValue(from.toString(c_dateFormat));
    if (!exec(query, "Erreur requête séances :"))
        return sessions;
    while (query.next()) {
        Session s;
        s.section = query.value(0).toString();
        s.module  = query.value(1).toString();
        s.date    = query.value(2).toString();
        s.start   = query.value(3).toString();
        s.duration = query.value(4).toString();
        s.id      = query.value(5).toInt();
        s.type    = query.value(6).toString();
        sessions.append(s);
    }
    return sessions;
}

int SqliteSessionRepository::insert(int moduleId, int typeId, const QDate &date, const QString &startTime, int duration) {
    QSqlQuery query;
    query.prepare(R"(
        INSERT INTO seance (module_id, type_id, date, heure_debut, duree)
        VALUES (?, ?, ?, ?, ?)
    )");
    query.addBindValue(moduleId);
    query.addBindValue(typeId);
    query.addBindValue(date.toString(c_dateFormat));
    query.addBindValue(startTime);
    query.addBindValue(duration);
    if (!exec(query, "Erreur lors de l'ajout de la séance:"))
        return -1;
    return query.lastInsertId().toInt();
}

bool SqliteSessionRepository::remove(int sessionId) {
    return execInTransaction({
        "DELETE FROM absence WHERE seance_id = ?",
        "DELETE FROM seance WHERE id = ?"
    }, sessionId, "Erreur suppression séance:");
}

int SqliteSessionRepository::count(int moduleId, const QList<int> &typeIds, const QDate &until) {
    if (typeIds.isEmpty())
        return 0;
    QString request {"SELECT COUNT(*) FROM seance WHERE module_id = ?"};
    if (until.isValid())
        request += " AND date <= ?";
    request += typeFilter("type_id", typeIds);

    QSqlQuery query;
    query.prepare(request);
    query.addBindValue(moduleId);
    if (until.isValid())
        query.addBindValue(until.toString(c_dateFormat));
    bindTypeIds(query, typeIds);
    if (exec(query, "Erreur requête séances :") && query.next())
        return query.value(0).toInt();
    return 0;
}

// ---------------------------------------------------------------- Absence

QList<am::Etudiant> SqliteAbsenceRepository::findBySession(int sessionId) {
    QList<am::Etudiant> students;
    QSqlQuery query;
    query.prepare(R"(
SELECT absence.id,absence.presence_id,etudiant.inscri, etudiant.nom, etudiant.prenom
FROM absence
JOIN etudiant ON absence.etudiant_id = etudiant.id
WHERE absence.seance_id = ? )");
    query.addBindValue(sessionId);
    if (!exec(query, "Erreur requête absences:"))
        return students;
    while (query.next()) {
        am::Etudiant e;
        e.id = query.value(0).toInt();
        e.presence = query.value(1).toInt();
        e.inscri = query.value(2).toString();
        e.nom = query.value(3).toString();
        e.prenom = query.value(4).toString();
        students.append(e);
    }
    return students;
}

bool SqliteAbsenceRepository::insert(int sessionId, int studentId, int presenceId, const QDate &date) {
    QSqlQuery query;
    query.prepare(R"(
        INSERT INTO absence (seance_id, etudiant_id, presence_id, date)
        VALUES (?, ?, ?, ?)
    )");
    query.addBindValue(sessionId);
    query.addBindValue(studentId);
    query.addBindValue(presenceId);
    query.addBindValue(date.toString(c_dateFormat));
    return exec(query, "Erreur lors de l'ajout d'une absence:");
}

bool SqliteAbsenceRepository::setPresence(int absenceId, int presenceId) {
    QSqlQuery query;
    query.prepare("UPDATE absence SET presence_id = ? WHERE id = ?");
    query.addBindValue(presenceId);
    query.addBindValue(absenceId);
    return exec(query, "Erreur UPDATE absence:");
}

int SqliteAbsenceRepository::countAbsences(int studentId, int moduleId, const QList<int> &typeIds, const QDate &until) {
    if (typeIds.isEmpty())
        return 0;
    QSqlQuery query;
    query.prepare(R"(
                select count(*) from absence ab
                join seance s on ab.seance_id=s.id
                join presence on ab.presence_id=presence.id
                where ab.etudiant_id=? and s.module_id=? and (presence.nom!='Présent' and presence.nom!='Retard') and date(s.date)<=?
                    )" + typeFilter("s.type_id", typeIds));
    query.addBindValue(studentId);
    query.addBindValue(moduleId);
    query.addBindValue(until.toString(c_dateFormat));
    bindTypeIds(query, typeIds);
    if (exec(query, "Erreur chargement nbr présences :") && query.next())
        return query.value(0).toInt();
    return 0;
}
