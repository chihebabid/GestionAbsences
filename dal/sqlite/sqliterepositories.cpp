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

    // Décompte des états de présence (colonnes presence_id et duree), voir readTally()
    QString tallyColumns(const QString &presence = "a.presence_id", const QString &duration = "s.duree") {
        QStringList columns;
        for (const int id : {PresenceId::Present, PresenceId::Absent, PresenceId::Late,
                             PresenceId::Excused, PresenceId::Unmarked})
            columns << QString("COUNT(CASE WHEN %1 = %2 THEN 1 END)").arg(presence).arg(id);
        for (const int id : {PresenceId::Absent, PresenceId::Late})
            columns << QString("COALESCE(SUM(CASE WHEN %1 = %2 THEN %3 END), 0)").arg(presence).arg(id).arg(duration);
        columns << QString("COALESCE(SUM(CASE WHEN %1 <> %2 THEN %3 END), 0)").arg(presence).arg(PresenceId::Unmarked).arg(duration);
        return columns.join(", ");
    }

    // Lit les 8 colonnes de tallyColumns() à partir de first
    PresenceTally readTally(const QSqlQuery &query, const int first) {
        PresenceTally t;
        int column {first};
        for (int *field : {&t.present, &t.absent, &t.late, &t.excused, &t.unmarked,
                           &t.absentMinutes, &t.lateMinutes, &t.markedMinutes})
            *field = query.value(column++).toInt();
        return t;
    }
}

bool SqliteRepository::exec(QSqlQuery &query, const char *context) const {
    if (!query.exec()) {
        m_ctx.lastError = query.lastError().text();
        qWarning() << context << query.lastError();
        return false;
    }
    m_ctx.lastError.clear();
    return true;
}

bool sqliteTransaction(SqliteContext &ctx, const std::function<bool()> &work) {
    // Transaction imbriquée : la transaction englobante valide ou annule l'ensemble
    if (ctx.inTransaction)
        return work();
    QSqlDatabase db {QSqlDatabase::database()};
    if (!db.transaction()) {
        ctx.lastError = db.lastError().text();
        qWarning() << "Erreur début de transaction:" << db.lastError();
        return false;
    }
    ctx.inTransaction = true;
    const bool ok {work()};
    ctx.inTransaction = false;
    if (ok && db.commit())
        return true;
    if (ok) {
        ctx.lastError = db.lastError().text();
        qWarning() << "Erreur validation de la transaction:" << db.lastError();
    }
    db.rollback();
    return false;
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
    // Un module propre à chaque section : deux sections peuvent avoir un module de même nom
    // sans partager ses séances (ni les supprimer ensemble).
    // Pas de module orphelin si l'association échoue : tout est créé, ou rien
    return sqliteTransaction(m_ctx, [&]() {
        QSqlQuery query;
        query.prepare("INSERT INTO module (nom) VALUES (?)");
        query.addBindValue(nom);
        if (!exec(query, "Erreur insertion module :"))
            return false;
        const int moduleId {query.lastInsertId().toInt()};

        // L'année référencée doit exister (clé étrangère)
        query.prepare("INSERT OR IGNORE INTO annee_universitaire (id, annee) VALUES (?, ?)");
        query.addBindValue(anneeId);
        query.addBindValue(QString::number(anneeId));
        if (!exec(query, "Erreur insertion annee_universitaire :"))
            return false;

        query.prepare(R"(
            INSERT INTO section_module (section_id, module_id, annee_id, semestre)
            VALUES (?, ?, ?, ?)
        )");
        query.addBindValue(sectionId);
        query.addBindValue(moduleId);
        query.addBindValue(anneeId);
        query.addBindValue(semestre);
        return exec(query, "Erreur insertion section_module :");
    });
}

bool SqliteModuleRepository::remove(int moduleId) {
    // Associations, séances et absences supprimées par ON DELETE CASCADE
    QSqlQuery query;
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
        WHERE section_id = ?
        ORDER BY nom COLLATE NOCASE, prenom COLLATE NOCASE )");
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
        ORDER BY e.nom COLLATE NOCASE, e.prenom COLLATE NOCASE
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

// Texte vide et non NULL : une QString nulle (champ absent) serait enregistrée comme NULL,
// refusée par les colonnes NOT NULL (ex. e-mail non renseigné)
static QString notNull(const QString &value) {
    return value.isNull() ? QString{""} : value;
}

bool SqliteStudentRepository::insert(const StudentRecord &student, int sectionId) {
    QSqlQuery query;
    query.prepare("INSERT INTO etudiant (inscri,nom,prenom,mail,section_id) VALUES (?,?,?,?,?)");
    query.addBindValue(notNull(student.inscri));
    query.addBindValue(notNull(student.lastName));
    query.addBindValue(notNull(student.firstName));
    query.addBindValue(notNull(student.mail));
    query.addBindValue(sectionId);
    return exec(query, "Erreur insert étudiant:");
}

std::optional<StudentRecord> SqliteStudentRepository::find(int studentId) {
    QSqlQuery query;
    query.prepare(R"(
        SELECT e.id, e.inscri, e.nom, COALESCE(e.prenom, ''), e.mail, se.nom
        FROM etudiant e
        LEFT JOIN section se ON se.id = e.section_id
        WHERE e.id = ?
    )");
    query.addBindValue(studentId);
    if (!exec(query, "Erreur requête étudiant:") || !query.next())
        return std::nullopt;
    return StudentRecord{query.value(0).toInt(), query.value(1).toString(), query.value(2).toString(),
                         query.value(3).toString(), query.value(4).toString(), false, query.value(5).toString()};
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
    query.addBindValue(notNull(value));
    query.addBindValue(studentId);
    return exec(query, "Erreur update étudiant:");
}

bool SqliteStudentRepository::remove(int studentId) {
    // Absences supprimées par ON DELETE CASCADE
    QSqlQuery query;
    query.prepare("DELETE FROM etudiant WHERE id = ?");
    query.addBindValue(studentId);
    return exec(query, "Erreur suppression étudiant:");
}

// ---------------------------------------------------------------- Séance

QList<Session> SqliteSessionRepository::find(const SessionFilter &filter) {
    QList<Session> sessions;
    QStringList conditions {"1"};
    QVariantList values;
    if (filter.from.isValid()) {
        conditions << "seance.date >= ?";
        values << filter.from.toString(c_dateFormat);
    }
    if (filter.to.isValid()) {
        conditions << "seance.date <= ?";
        values << filter.to.toString(c_dateFormat);
    }
    if (filter.serieId >= 0) {
        conditions << "seance.serie_id = ?";
        values << filter.serieId;
    }
    if (filter.sessionId >= 0) {
        conditions << "seance.id = ?";
        values << filter.sessionId;
    }
    if (filter.sectionId >= 0) {
        conditions << "section_module.section_id = ?";
        values << filter.sectionId;
    }
    if (filter.semestre >= 0) {
        conditions << "section_module.semestre = ?";
        values << filter.semestre;
    }
    if (filter.moduleId >= 0) {
        conditions << "seance.module_id = ?";
        values << filter.moduleId;
    }
    QSqlQuery query;
    query.prepare(QString(R"(
    SELECT
    section.nom AS section_nom,
    module.nom AS module_nom,
    seance.date,
    seance.heure_debut,
    seance.duree,
    seance.id,
    type_cours.libelle,
    module.id, section.id, section_module.semestre, COALESCE(seance.serie_id, -1),
    EXISTS (SELECT 1 FROM absence a WHERE a.seance_id = seance.id AND a.presence_id <> %2)
    FROM seance
    JOIN type_cours ON seance.type_id = type_cours.id
    JOIN module ON seance.module_id = module.id
    JOIN section_module ON section_module.module_id = module.id
    JOIN section ON section.id = section_module.section_id
    WHERE %1
    ORDER BY seance.date ASC, seance.heure_debut ASC
    )").arg(conditions.join(" AND ")).arg(PresenceId::Unmarked));
    for (const QVariant &value : values)
        query.addBindValue(value);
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
        s.moduleId = query.value(7).toInt();
        s.sectionId = query.value(8).toInt();
        s.semestre = query.value(9).toInt();
        s.serieId = query.value(10).toInt();
        s.marked = query.value(11).toBool();
        sessions.append(s);
    }
    return sessions;
}

int SqliteSessionRepository::nextSerieId() {
    QSqlQuery query;
    query.prepare("SELECT COALESCE(MAX(serie_id), 0) + 1 FROM seance");
    if (exec(query, "Erreur lecture des séries :") && query.next())
        return query.value(0).toInt();
    return -1;
}

int SqliteSessionRepository::insert(int moduleId, int typeId, const QDate &date, const QString &startTime, int duration, int serieId) {
    QSqlQuery query;
    query.prepare(R"(
        INSERT INTO seance (module_id, type_id, date, heure_debut, duree, serie_id)
        VALUES (?, ?, ?, ?, ?, ?)
    )");
    query.addBindValue(moduleId);
    query.addBindValue(typeId);
    query.addBindValue(date.toString(c_dateFormat));
    query.addBindValue(startTime);
    query.addBindValue(duration);
    query.addBindValue(serieId < 0 ? QVariant{} : QVariant{serieId});
    if (!exec(query, "Erreur lors de l'ajout de la séance:"))
        return -1;
    return query.lastInsertId().toInt();
}

bool SqliteSessionRepository::reschedule(int sessionId, const QDate &date, const QString &startTime, int duration) {
    QSqlQuery query;
    query.prepare("UPDATE seance SET date = ?, heure_debut = ?, duree = ? WHERE id = ?");
    query.addBindValue(date.toString(c_dateFormat));
    query.addBindValue(startTime);
    query.addBindValue(duration);
    query.addBindValue(sessionId);
    return exec(query, "Erreur reprogrammation de la séance:");
}

bool SqliteSessionRepository::remove(int sessionId) {
    // Absences supprimées par ON DELETE CASCADE
    QSqlQuery query;
    query.prepare("DELETE FROM seance WHERE id = ?");
    query.addBindValue(sessionId);
    return exec(query, "Erreur suppression séance:");
}

int SqliteSessionRepository::count(int moduleId, const QList<int> &typeIds, const QDate &until, bool onlyMarked) {
    if (typeIds.isEmpty())
        return 0;
    QString request {"SELECT COUNT(*) FROM seance WHERE module_id = ?"};
    if (until.isValid())
        request += " AND date <= ?";
    if (onlyMarked)
        request += " AND EXISTS (SELECT 1 FROM absence a WHERE a.seance_id = seance.id AND a.presence_id <> ?)";
    request += typeFilter("type_id", typeIds);

    QSqlQuery query;
    query.prepare(request);
    query.addBindValue(moduleId);
    if (until.isValid())
        query.addBindValue(until.toString(c_dateFormat));
    if (onlyMarked)
        query.addBindValue(PresenceId::Unmarked);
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
WHERE absence.seance_id = ?
ORDER BY etudiant.nom COLLATE NOCASE, etudiant.prenom COLLATE NOCASE )");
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

bool SqliteAbsenceRepository::insert(int sessionId, int studentId, int presenceId) {
    QSqlQuery query;
    query.prepare(R"(
        INSERT INTO absence (seance_id, etudiant_id, presence_id)
        VALUES (?, ?, ?)
    )");
    query.addBindValue(sessionId);
    query.addBindValue(studentId);
    query.addBindValue(presenceId);
    return exec(query, "Erreur lors de l'ajout d'une absence:");
}

int SqliteAbsenceRepository::insertMissing(int sessionId) {
    QSqlQuery query;
    query.prepare(R"(
        INSERT INTO absence (seance_id, etudiant_id, presence_id)
        SELECT DISTINCT s.id, e.id, ?
        FROM seance s
        JOIN section_module sm ON sm.module_id = s.module_id
        JOIN etudiant e ON e.section_id = sm.section_id
        WHERE s.id = ?
          AND NOT EXISTS (SELECT 1 FROM absence a WHERE a.seance_id = s.id AND a.etudiant_id = e.id)
    )");
    query.addBindValue(PresenceId::Unmarked);
    query.addBindValue(sessionId);
    if (!exec(query, "Erreur création des absences manquantes:"))
        return -1;
    return query.numRowsAffected();
}

bool SqliteAbsenceRepository::setPresence(int absenceId, int presenceId) {
    QSqlQuery query;
    query.prepare("UPDATE absence SET presence_id = ? WHERE id = ?");
    query.addBindValue(presenceId);
    query.addBindValue(absenceId);
    return exec(query, "Erreur UPDATE absence:");
}

int SqliteAbsenceRepository::setPresenceForSession(int sessionId, int presenceId, int fromPresenceId) {
    QSqlQuery query;
    query.prepare("UPDATE absence SET presence_id = ? WHERE seance_id = ? AND (presence_id = ? OR ? < 0)");
    query.addBindValue(presenceId);
    query.addBindValue(sessionId);
    query.addBindValue(fromPresenceId);
    query.addBindValue(fromPresenceId);
    if (!exec(query, "Erreur UPDATE absences de la séance:"))
        return -1;
    return query.numRowsAffected();
}

QList<StudentAbsence> SqliteAbsenceRepository::summarize(int moduleId, const QList<int> &typeIds, const QDate &until) {
    QList<StudentAbsence> students;
    // Sans type de séance, aucune séance n'est retenue
    const QString types {typeIds.isEmpty() ? " AND 0" : typeFilter("s.type_id", typeIds)};
    QSqlQuery query;
    query.prepare(QString(R"(
        SELECT e.id, e.inscri, e.nom, e.prenom, e.mail,
               %2
        FROM etudiant e
        LEFT JOIN (
            SELECT a.etudiant_id, a.presence_id, s.duree
            FROM absence a
            JOIN seance s ON s.id = a.seance_id
            WHERE s.module_id = ? AND s.date <= ? %1
        ) x ON x.etudiant_id = e.id
        WHERE e.section_id IN (SELECT section_id FROM section_module WHERE module_id = ?)
        GROUP BY e.id
        ORDER BY e.nom COLLATE NOCASE, e.prenom COLLATE NOCASE
    )").arg(types, tallyColumns("x.presence_id", "x.duree")));
    query.addBindValue(moduleId);
    query.addBindValue(until.toString(c_dateFormat));
    bindTypeIds(query, typeIds);
    query.addBindValue(moduleId);
    if (!exec(query, "Erreur synthèse des absences :"))
        return students;
    while (query.next()) {
        StudentAbsence e;
        e.id = query.value(0).toInt();
        e.inscri = query.value(1).toString();
        e.lastName = query.value(2).toString();
        e.firstName = query.value(3).toString();
        e.mail = query.value(4).toString();
        e.tally = readTally(query, 5);
        e.nbAbsences = e.tally.absent;
        e.nbJustified = e.tally.excused;
        students.append(e);
    }
    return students;
}

QList<PresenceCount> SqliteAbsenceRepository::countByPresence(int studentId, int moduleId, const QList<int> &typeIds, const QDate &until) {
    QList<PresenceCount> counts;
    if (typeIds.isEmpty())
        return counts;
    QSqlQuery query;
    query.prepare(R"(
        SELECT a.presence_id, p.nom, COUNT(*)
        FROM absence a
        JOIN seance s ON s.id = a.seance_id
        JOIN presence p ON p.id = a.presence_id
        WHERE a.etudiant_id = ? AND s.module_id = ? AND s.date <= ?
    )" + typeFilter("s.type_id", typeIds) + " GROUP BY a.presence_id, p.nom ORDER BY a.presence_id");
    query.addBindValue(studentId);
    query.addBindValue(moduleId);
    query.addBindValue(until.toString(c_dateFormat));
    bindTypeIds(query, typeIds);
    if (!exec(query, "Erreur répartition des présences :"))
        return counts;
    while (query.next())
        counts.append(PresenceCount{query.value(0).toInt(), query.value(1).toString(), query.value(2).toInt()});
    return counts;
}

QList<AbsenceDetail> SqliteAbsenceRepository::findDetails(int studentId, int moduleId, const QList<int> &typeIds, const QDate &until) {
    QList<AbsenceDetail> details;
    if (typeIds.isEmpty())
        return details;
    QSqlQuery query;
    query.prepare(R"(
        SELECT a.id, s.date, s.heure_debut, s.duree, t.libelle, a.presence_id, p.nom, COALESCE(a.note, '')
        FROM absence a
        JOIN seance s ON s.id = a.seance_id
        JOIN type_cours t ON t.id = s.type_id
        JOIN presence p ON p.id = a.presence_id
        WHERE a.etudiant_id = ? AND s.module_id = ? AND s.date <= ?
          AND a.presence_id IN (?, ?, ?)
    )" + typeFilter("s.type_id", typeIds) + " ORDER BY s.date, s.heure_debut");
    query.addBindValue(studentId);
    query.addBindValue(moduleId);
    query.addBindValue(until.toString(c_dateFormat));
    query.addBindValue(PresenceId::Absent);
    query.addBindValue(PresenceId::Late);
    query.addBindValue(PresenceId::Excused);
    bindTypeIds(query, typeIds);
    if (!exec(query, "Erreur détail des absences :"))
        return details;
    while (query.next()) {
        details.append(AbsenceDetail{query.value(0).toInt(), query.value(1).toString(),
                                     query.value(2).toString(), query.value(3).toInt(),
                                     query.value(4).toString(), query.value(5).toInt(),
                                     query.value(6).toString(), query.value(7).toString()});
    }
    return details;
}

QList<AbsenceDetail> SqliteAbsenceRepository::findDetailsForStudent(int studentId, int semestre, const QDate &until) {
    QList<AbsenceDetail> details;
    QSqlQuery query;
    query.prepare(R"(
        SELECT a.id, s.date, s.heure_debut, s.duree, t.libelle, a.presence_id, p.nom, COALESCE(a.note, ''), m.nom
        FROM absence a
        JOIN etudiant e ON e.id = a.etudiant_id
        JOIN seance s ON s.id = a.seance_id
        JOIN module m ON m.id = s.module_id
        JOIN section_module sm ON sm.module_id = m.id AND sm.section_id = e.section_id AND sm.semestre = ?
        JOIN type_cours t ON t.id = s.type_id
        JOIN presence p ON p.id = a.presence_id
        WHERE a.etudiant_id = ? AND s.date <= ? AND a.presence_id IN (?, ?, ?)
        ORDER BY s.date, s.heure_debut, m.nom COLLATE NOCASE
    )");
    query.addBindValue(semestre);
    query.addBindValue(studentId);
    query.addBindValue(until.toString(c_dateFormat));
    query.addBindValue(PresenceId::Absent);
    query.addBindValue(PresenceId::Late);
    query.addBindValue(PresenceId::Excused);
    if (!exec(query, "Erreur détail des absences de l'étudiant :"))
        return details;
    while (query.next()) {
        details.append(AbsenceDetail{query.value(0).toInt(), query.value(1).toString(),
                                     query.value(2).toString(), query.value(3).toInt(),
                                     query.value(4).toString(), query.value(5).toInt(),
                                     query.value(6).toString(), query.value(7).toString(),
                                     query.value(8).toString()});
    }
    return details;
}

bool SqliteAbsenceRepository::setNote(int absenceId, const QString &note) {
    QSqlQuery query;
    query.prepare("UPDATE absence SET note = ? WHERE id = ?");
    query.addBindValue(note.trimmed().isEmpty() ? QVariant{} : QVariant{note.trimmed()});
    query.addBindValue(absenceId);
    return exec(query, "Erreur enregistrement de la note:");
}

// ---------------------------------------------------------------- Statistiques

namespace {
    // Séances effectuées (colonne id de la séance) : au moins une présence saisie,
    // même règle que ISessionRepository::count(..., onlyMarked)
    QString doneColumn(const QString &sessionId) {
        return QString("COUNT(DISTINCT CASE WHEN a.presence_id <> %1 THEN %2 END)")
            .arg(PresenceId::Unmarked).arg(sessionId);
    }
}

QList<StatRow> SqliteStatisticsRepository::fetch(const QString &request, const QVariantList &values) {
    QList<StatRow> rows;
    QSqlQuery query;
    query.prepare(request);
    for (const QVariant &value : values)
        query.addBindValue(value);
    if (!exec(query, "Erreur statistiques :"))
        return rows;
    while (query.next()) {
        StatRow row;
        row.id = query.value(0).toInt();
        row.label = query.value(1).toString();
        row.detail = query.value(2).toString();
        row.sessions = query.value(3).toInt();
        row.planned = query.value(4).toInt();
        row.students = query.value(5).toInt();
        row.tally = readTally(query, 6);
        row.past = query.value(14).toInt();
        rows.append(row);
    }
    return rows;
}

QList<StatRow> SqliteStatisticsRepository::byModule(int sectionId, int semestre, const QDate &until) {
    return fetch(QString(R"(
        SELECT m.id, m.nom, '', %2,
               (SELECT COUNT(*) FROM seance sp WHERE sp.module_id = m.id), 0, %1, COUNT(DISTINCT s.id)
        FROM section_module sm
        JOIN module m ON m.id = sm.module_id
        LEFT JOIN seance s ON s.module_id = m.id AND s.date <= ?
        LEFT JOIN absence a ON a.seance_id = s.id
        WHERE sm.section_id = ? AND sm.semestre = ?
        GROUP BY m.id, m.nom
        ORDER BY m.nom COLLATE NOCASE
    )").arg(tallyColumns(), doneColumn("s.id")), {until.toString(c_dateFormat), sectionId, semestre});
}

QList<StatRow> SqliteStatisticsRepository::bySection(int semestre, const QDate &until) {
    return fetch(QString(R"(
        SELECT se.id, se.nom, '', %2,
               (SELECT COUNT(*) FROM seance sp JOIN section_module smp ON smp.module_id = sp.module_id
                WHERE smp.section_id = se.id AND smp.semestre = ?),
               (SELECT COUNT(*) FROM etudiant e WHERE e.section_id = se.id), %1, COUNT(DISTINCT s.id)
        FROM section se
        LEFT JOIN section_module sm ON sm.section_id = se.id AND sm.semestre = ?
        LEFT JOIN seance s ON s.module_id = sm.module_id AND s.date <= ?
        LEFT JOIN absence a ON a.seance_id = s.id
        GROUP BY se.id, se.nom
        ORDER BY se.nom COLLATE NOCASE
    )").arg(tallyColumns(), doneColumn("s.id")), {semestre, semestre, until.toString(c_dateFormat)});
}

QList<StatRow> SqliteStatisticsRepository::bySession(int sectionId, int semestre, int moduleId, const QDate &until) {
    QVariantList values {sectionId, semestre, until.toString(c_dateFormat)};
    QString moduleFilter;
    if (moduleId >= 0) {
        moduleFilter = " AND s.module_id = ?";
        values << moduleId;
    }
    return fetch(QString(R"(
        SELECT s.id, s.date, m.nom || ' (' || t.libelle || ')', %3, 1, 0, %1, 1
        FROM seance s
        JOIN section_module sm ON sm.module_id = s.module_id
        JOIN module m ON m.id = s.module_id
        JOIN type_cours t ON t.id = s.type_id
        LEFT JOIN absence a ON a.seance_id = s.id
        WHERE sm.section_id = ? AND sm.semestre = ? AND s.date <= ?%2
        GROUP BY s.id
        ORDER BY s.date, s.heure_debut
    )").arg(tallyColumns(), moduleFilter, doneColumn("s.id")), values);
}

QList<StatRow> SqliteStatisticsRepository::byStudent(int sectionId, int semestre, int moduleId, const QDate &until) {
    QVariantList values {sectionId, semestre, until.toString(c_dateFormat)};
    QString moduleFilter;
    if (moduleId >= 0) {
        moduleFilter = " AND sp.module_id = ?";
        values << moduleId;
    }
    values << sectionId;
    return fetch(QString(R"(
        SELECT e.id, e.nom || ' ' || e.prenom, e.inscri, %3, 0, 0, %1, COUNT(DISTINCT a.seance_id)
        FROM etudiant e
        LEFT JOIN absence a ON a.etudiant_id = e.id AND a.seance_id IN (
            SELECT sp.id FROM seance sp
            JOIN section_module sm ON sm.module_id = sp.module_id
            WHERE sm.section_id = ? AND sm.semestre = ? AND sp.date <= ?%2)
        LEFT JOIN seance s ON s.id = a.seance_id
        WHERE e.section_id = ?
        GROUP BY e.id
        ORDER BY e.nom COLLATE NOCASE, e.prenom COLLATE NOCASE
    )").arg(tallyColumns(), moduleFilter, doneColumn("a.seance_id")), values);
}

QList<StatRow> SqliteStatisticsRepository::byModuleForStudent(int studentId, int semestre, const QDate &until) {
    return fetch(QString(R"(
        SELECT m.id, m.nom, '', %2,
               (SELECT COUNT(*) FROM seance sp WHERE sp.module_id = m.id), 0, %1, COUNT(DISTINCT s.id)
        FROM etudiant e
        JOIN section_module sm ON sm.section_id = e.section_id AND sm.semestre = ?
        JOIN module m ON m.id = sm.module_id
        LEFT JOIN seance s ON s.module_id = m.id AND s.date <= ?
        LEFT JOIN absence a ON a.seance_id = s.id AND a.etudiant_id = e.id
        WHERE e.id = ?
        GROUP BY m.id, m.nom
        ORDER BY m.nom COLLATE NOCASE
    )").arg(tallyColumns(), doneColumn("s.id")), {semestre, until.toString(c_dateFormat), studentId});
}

QList<StudentModuleTally> SqliteStatisticsRepository::byStudentAndModule(const QDate &until) {
    QList<StudentModuleTally> rows;
    QSqlQuery query;
    query.prepare(QString(R"(
        SELECT e.id, m.id, e.nom || ' ' || COALESCE(e.prenom, ''), se.nom, m.nom, %1,
               (SELECT MIN(sm.semestre) FROM section_module sm WHERE sm.module_id = m.id)
        FROM absence a
        JOIN seance s ON s.id = a.seance_id
        JOIN etudiant e ON e.id = a.etudiant_id
        JOIN section se ON se.id = e.section_id
        JOIN module m ON m.id = s.module_id
        WHERE s.date <= ?
        GROUP BY e.id, m.id
        HAVING COUNT(CASE WHEN a.presence_id IN (%2, %3) THEN 1 END) > 0
        ORDER BY e.nom COLLATE NOCASE, e.prenom COLLATE NOCASE
    )").arg(tallyColumns()).arg(PresenceId::Absent).arg(PresenceId::Late));
    query.addBindValue(until.toString(c_dateFormat));
    if (!exec(query, "Erreur absences par étudiant et module :"))
        return rows;
    while (query.next()) {
        rows.append(StudentModuleTally{query.value(0).toInt(), query.value(1).toInt(), query.value(2).toString(),
                                       query.value(3).toString(), query.value(4).toString(), readTally(query, 5),
                                       query.value(13).toInt()});
    }
    return rows;
}
