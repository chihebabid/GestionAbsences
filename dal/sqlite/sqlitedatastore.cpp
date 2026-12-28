#include "sqlitedatastore.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>

namespace {
    // Version du schéma, mémorisée dans PRAGMA user_version
    // 1 : ON DELETE CASCADE, état de présence "Justifié"
    // 2 : un module par section (modules partagés séparés), note de justification des absences
    // 3 : une seule absence par séance et étudiant, date de l'absence supprimée (celle de la séance
    //     fait foi), index, tables enseignant et enseignant_module supprimées (inutilisées),
    //     série des séances répétées
    constexpr int c_schemaVersion {4};

    struct TableDef {
        const char *name;
        const char *columns;
    };

    // Définition des tables, partagée par la création et la mise à jour du schéma
    const TableDef c_tables[] {
        // Année universitaire
        {"annee_universitaire", R"((
            id INTEGER PRIMARY KEY,
            annee TEXT NOT NULL UNIQUE
        ))"},

        // Section
        {"section", R"((
            id INTEGER PRIMARY KEY,
            nom TEXT NOT NULL UNIQUE
        ))"},

        // Module
        {"module", R"((
            id INTEGER PRIMARY KEY,
            nom TEXT NOT NULL
        ))"},

        // Section_Module
        {"section_module", R"((
            id INTEGER PRIMARY KEY,
            section_id INTEGER NOT NULL,
            module_id INTEGER NOT NULL,
            annee_id INTEGER NOT NULL,
            semestre INTEGER NOT NULL CHECK(semestre IN (1, 2)),
            FOREIGN KEY(section_id) REFERENCES section(id) ON DELETE CASCADE,
            FOREIGN KEY(module_id) REFERENCES module(id) ON DELETE CASCADE,
            FOREIGN KEY(annee_id) REFERENCES annee_universitaire(id),
            UNIQUE(section_id, module_id, annee_id, semestre)
        ))"},

        // Étudiant : une section contenant des étudiants ne peut pas être supprimée
        {"etudiant", R"((
            id INTEGER PRIMARY KEY,
            inscri TEXT NOT NULL UNIQUE,
            nom TEXT NOT NULL,
            prenom TEXT,
            mail TEXT NOT NULL,
            section_id INTEGER NOT NULL,
            FOREIGN KEY(section_id) REFERENCES section(id)
        ))"},

        // Type de cours
        {"type_cours", R"((
            id INTEGER PRIMARY KEY,
            libelle TEXT UNIQUE
        ))"},

        // Séance
        {"seance", R"((
            id INTEGER PRIMARY KEY,
            module_id INTEGER NOT NULL,
            type_id INTEGER NOT NULL,
            date TEXT NOT NULL,
            heure_debut TEXT NOT NULL,
            duree INTEGER NOT NULL,
            serie_id INTEGER,
            FOREIGN KEY(module_id) REFERENCES module(id) ON DELETE CASCADE,
            FOREIGN KEY(type_id) REFERENCES type_cours(id)
        ))"},

        // Présence
        {"presence", R"((
            id INTEGER PRIMARY KEY,
            nom TEXT NOT NULL
        ))"},

        // Absence : une seule par séance et étudiant (la date est celle de la séance)
        {"absence", R"((
            id INTEGER PRIMARY KEY,
            seance_id INTEGER NOT NULL,
            etudiant_id INTEGER NOT NULL,
            presence_id INTEGER NOT NULL,
            note TEXT,
            FOREIGN KEY(seance_id) REFERENCES seance(id) ON DELETE CASCADE,
            FOREIGN KEY(etudiant_id) REFERENCES etudiant(id) ON DELETE CASCADE,
            FOREIGN KEY(presence_id) REFERENCES presence(id),
            UNIQUE(seance_id, etudiant_id)
        ))"},
    };

    // Index des clés étrangères et des filtres fréquents. absence(seance_id) et
    // section_module(section_id) sont déjà couverts par l'index de leur contrainte UNIQUE
    const QStringList c_indexes {
        "CREATE INDEX IF NOT EXISTS idx_absence_etudiant ON absence(etudiant_id)",
        "CREATE INDEX IF NOT EXISTS idx_seance_module_date ON seance(module_id, date)",
        "CREATE INDEX IF NOT EXISTS idx_etudiant_section ON etudiant(section_id)",
        "CREATE INDEX IF NOT EXISTS idx_section_module_module ON section_module(module_id)",
        "CREATE INDEX IF NOT EXISTS idx_seance_serie ON seance(serie_id)",
    };

    // Tables modifiées depuis la version 1 : définitions d'origine, pour la mise à jour vers cette version
    const TableDef c_tablesV1[] {
        {"seance", R"((
            id INTEGER PRIMARY KEY,
            module_id INTEGER NOT NULL,
            type_id INTEGER NOT NULL,
            date TEXT NOT NULL,
            heure_debut TEXT NOT NULL,
            duree INTEGER NOT NULL,
            FOREIGN KEY(module_id) REFERENCES module(id) ON DELETE CASCADE,
            FOREIGN KEY(type_id) REFERENCES type_cours(id)
        ))"},
        {"enseignant_module", R"((
            id INTEGER PRIMARY KEY,
            enseignant_id INTEGER NOT NULL,
            section_module_id INTEGER NOT NULL,
            FOREIGN KEY(enseignant_id) REFERENCES enseignant(id) ON DELETE CASCADE,
            FOREIGN KEY(section_module_id) REFERENCES section_module(id) ON DELETE CASCADE,
            UNIQUE(enseignant_id, section_module_id)
        ))"},
        {"absence", R"((
            id INTEGER PRIMARY KEY,
            seance_id INTEGER NOT NULL,
            etudiant_id INTEGER NOT NULL,
            presence_id INTEGER NOT NULL,
            date TEXT NOT NULL,
            note TEXT,
            FOREIGN KEY(seance_id) REFERENCES seance(id) ON DELETE CASCADE,
            FOREIGN KEY(etudiant_id) REFERENCES etudiant(id) ON DELETE CASCADE,
            FOREIGN KEY(presence_id) REFERENCES presence(id)
        ))"},
    };

    // Tables reconstruites lors de la mise à jour vers la version 1 (ajout de ON DELETE CASCADE),
    // dans l'ordre des dépendances. Seules les lignes dont les parents existent sont conservées.
    const QList<QPair<QString, QString>> c_rebuiltTables {
        {"section_module", "WHERE section_id IN (SELECT id FROM section) AND module_id IN (SELECT id FROM module)"},
        {"enseignant_module", "WHERE enseignant_id IN (SELECT id FROM enseignant) AND section_module_id IN (SELECT id FROM section_module)"},
        {"seance", "WHERE module_id IN (SELECT id FROM module)"},
        {"absence", "WHERE seance_id IN (SELECT id FROM seance) AND etudiant_id IN (SELECT id FROM etudiant)"},
    };

    const char *columnsOf(const QString &table) {
        for (const TableDef &t : c_tables) {
            if (table == t.name)
                return t.columns;
        }
        return "";
    }

    // Définition d'une table en version 1
    const char *columnsOfV1(const QString &table) {
        for (const TableDef &t : c_tablesV1) {
            if (table == t.name)
                return t.columns;
        }
        return columnsOf(table);
    }

    // Données initiales
    const QStringList c_seeds {
        // INSERTS pour type_cours
        R"(INSERT OR IGNORE INTO type_cours (id, libelle) VALUES
            (1, 'Cours'),
            (2, 'TD'),
            (3, 'TP'),
            (4, 'CI')
        )",

        // INSERTS pour presence
        R"(INSERT OR IGNORE INTO presence (id, nom) VALUES
            (1, ''),
            (2, 'Présent'),
            (3, 'Absent'),
            (4, 'Retard'),
            (5, 'Justifié')
        )"
    };
}

// ---------------------------------------------------------------- Connexion

QString SqliteConnection::nameSuffix() const {
    return ".db";
}

QString SqliteConnection::defaultName(const QString &baseName) {
    // Dossier de données de l'application (indépendant du dossier de lancement)
    const QString dir {QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)};
    QDir().mkpath(dir);
    const QString fileName {baseName + nameSuffix()};
    const QString path {QDir(dir).filePath(fileName)};
    // Les versions précédentes créaient la base dans le dossier courant : la recopier
    if (!QFile::exists(path) && QFile::exists(fileName)) {
        if (QFile::copy(fileName, path)) {
            qInfo() << "Base" << QFileInfo(fileName).absoluteFilePath() << "copiée vers" << path;
        } else {
            qWarning() << "Impossible de copier la base" << fileName << "vers" << path;
        }
    }
    return path;
}

bool SqliteConnection::exists(const QString &name) const {
    return QFile::exists(name);
}

bool SqliteConnection::open(const QString &name) {
    // Libérer l'éventuelle connexion précédente
    close();
    m_db = QSqlDatabase::addDatabase("QSQLITE");
    m_db.setDatabaseName(name);
    if (!m_db.open()) {
        qWarning() << "Erreur d'ouverture de la base :" << m_db.lastError().text();
        close();
        return false;
    }
    // SQLite n'accède au fichier qu'à la première requête : vérifier qu'il s'agit bien d'une base
    {
        QSqlQuery check;
        if (!check.exec("SELECT COUNT(*) FROM sqlite_master")) {
            qWarning() << "Fichier illisible ou qui n'est pas une base SQLite :" << name << check.lastError().text();
            check.finish();
            close();
            return false;
        }
    }
    // SQLite n'applique les clés étrangères que si elles sont activées pour la connexion
    QSqlQuery query;
    if (!query.exec("PRAGMA foreign_keys = ON")) {
        qWarning() << "Erreur activation des clés étrangères :" << query.lastError().text();
    }
    if (!upgradeSchema()) {
        // La mise à jour est annulée (transaction) : ne pas travailler sur un schéma incompatible
        qWarning() << "La mise à jour du schéma a échoué :" << name;
        query.finish();
        close();
        return false;
    }
    // Journal WAL : écritures plus rapides (appel). Refusé sur certains supports (ex. dossier
    // réseau) : SQLite garde alors son mode habituel, sans conséquence
    if (!query.exec("PRAGMA journal_mode = WAL") || !query.next() || query.value(0).toString() != "wal") {
        qWarning() << "Journal WAL indisponible pour la base :" << name;
    }
    return true;
}

bool SqliteConnection::create(const QString &name) {
    if (!open(name))
        return false;
    createSchema();
    return true;
}

bool SqliteConnection::drop(const QString &name) {
    bool ok {QFile::remove(name)};
    for (const char *suffix : {"-wal", "-shm"}) {
        if (QFile::exists(name + suffix))
            ok = QFile::remove(name + suffix) && ok;
    }
    return ok;
}

bool SqliteConnection::backup(const QString &target) {
    // La base ouverte ne peut pas être sa propre sauvegarde
    if (!isOpen() || QFileInfo(target).absoluteFilePath() == QFileInfo(m_db.databaseName()).absoluteFilePath()
        || (QFile::exists(target) && QFileInfo(target).canonicalFilePath() == QFileInfo(m_db.databaseName()).canonicalFilePath()))
        return false;
    // Copie faite par SQLite (journal WAL compris), puis mise en place une fois complète
    const QString partial {target + ".part"};
    QFile::remove(partial);
    QSqlQuery query;
    query.prepare("VACUUM INTO ?");
    query.addBindValue(partial);
    if (!query.exec()) {
        qWarning() << "Erreur de sauvegarde :" << query.lastError().text();
        QFile::remove(partial);
        return false;
    }
    if ((QFile::exists(target) && !QFile::remove(target)) || !QFile::rename(partial, target)) {
        qWarning() << "Impossible d'écrire la sauvegarde :" << target;
        QFile::remove(partial);
        return false;
    }
    return true;
}

void SqliteConnection::close() {
    // Libérer la connexion avant de la supprimer
    m_db.close();
    m_db = QSqlDatabase{};
    if (QSqlDatabase::contains(QSqlDatabase::defaultConnection)) {
        QSqlDatabase::removeDatabase(QSqlDatabase::defaultConnection);
    }
}

bool SqliteConnection::isOpen() const {
    return m_db.isOpen();
}

void SqliteConnection::createSchema() {
    QSqlQuery query;
    QStringList stmts;
    for (const TableDef &t : c_tables) {
        stmts << QString("CREATE TABLE IF NOT EXISTS %1 %2").arg(t.name, t.columns);
    }
    stmts << c_indexes;
    stmts << c_seeds;
    stmts << QString("PRAGMA user_version = %1").arg(c_schemaVersion);

    for (const QString &stmt : stmts) {
        if (!query.exec(stmt)) {
            qWarning() << "Erreur SQL : " << query.lastError().text();
        }
    }
}

bool SqliteConnection::upgradeSchema() {
    QSqlQuery query;
    if (!query.exec("PRAGMA user_version") || !query.next()) {
        qWarning() << "Erreur lecture de la version du schéma :" << query.lastError().text();
        return false;
    }
    const int version {query.value(0).toInt()};
    // SQLite refuse de supprimer une table tant qu'une requête est en cours
    query.finish();
    // Base à jour, ou base vide en cours de création (createSchema() fixe la version)
    if (version >= c_schemaVersion || !m_db.tables().contains("absence"))
        return true;

    qInfo() << "Mise à jour du schéma de la base :" << version << "->" << c_schemaVersion;
    if (version < 1 && !upgradeToV1())
        return false;
    if (version < 2 && !upgradeToV2())
        return false;
    if (version < 3 && !upgradeToV3())
        return false;
    return upgradeToV4();
}

bool SqliteConnection::execAll(const QStringList &stmts) {
    QSqlQuery query;
    for (const QString &stmt : stmts) {
        if (!query.exec(stmt)) {
            qWarning() << "Erreur mise à jour du schéma :" << query.lastError().text() << stmt;
            return false;
        }
    }
    return true;
}

bool SqliteConnection::upgradeToV1() {
    QSqlQuery query;
    QStringList stmts;
    // Les années référencées par section_module doivent exister (la table était vide)
    stmts << "INSERT OR IGNORE INTO annee_universitaire (id, annee) SELECT DISTINCT annee_id, annee_id FROM section_module";
    // Reconstruction des tables : SQLite ne permet pas de modifier une clé étrangère
    for (const auto &[table, keep] : c_rebuiltTables) {
        // Colonnes de l'ancienne table (la nouvelle peut en compter davantage)
        QStringList columns;
        query.exec(QString("PRAGMA table_info(%1)").arg(table));
        while (query.next())
            columns << query.value(1).toString();
        // Libérer la requête : une table lue ne peut pas être supprimée
        query.finish();
        const QString list {columns.join(", ")};
        stmts << QString("CREATE TABLE %1_new %2").arg(table, columnsOfV1(table))
              << QString("INSERT INTO %1_new (%2) SELECT %2 FROM %1 %3").arg(table, list, keep)
              << QString("DROP TABLE %1").arg(table)
              << QString("ALTER TABLE %1_new RENAME TO %1").arg(table);
    }
    stmts << c_seeds;
    stmts << "PRAGMA user_version = 1";

    // Les clés étrangères doivent être désactivées pendant la reconstruction (hors transaction)
    query.exec("PRAGMA foreign_keys = OFF");
    bool ok {m_db.transaction() && execAll(stmts) && m_db.commit()};
    if (!ok) {
        m_db.rollback();
    }
    query.exec("PRAGMA foreign_keys = ON");

    // Signaler les incohérences restantes (ex. étudiants d'une section supprimée)
    if (ok && query.exec("PRAGMA foreign_key_check")) {
        int violations {};
        while (query.next())
            ++violations;
        if (violations) {
            qWarning() << "Références invalides restantes dans la base :" << violations;
        }
    }
    return ok;
}

bool SqliteConnection::upgradeToV2() {
    if (!m_db.transaction())
        return false;
    QSqlQuery query;
    bool ok {true};

    // Note de justification (base déjà en v1 : la colonne n'existe pas encore)
    QStringList columns;
    query.exec("PRAGMA table_info(absence)");
    while (query.next())
        columns << query.value(1).toString();
    query.finish();
    if (!columns.contains("note"))
        ok = execAll({"ALTER TABLE absence ADD COLUMN note TEXT"});

    // Modules partagés par plusieurs sections : une copie du module par association.
    // Les séances suivent la section de leurs étudiants (absences enregistrées).
    QList<int> shared;
    if (ok && query.exec("SELECT module_id FROM section_module GROUP BY module_id HAVING COUNT(*) > 1")) {
        while (query.next())
            shared << query.value(0).toInt();
        query.finish();
    }
    for (const int moduleId : shared) {
        if (!ok)
            break;
        QList<QPair<int, int>> links;   // (section_module.id, section_id)
        query.prepare("SELECT id, section_id FROM section_module WHERE module_id = ? ORDER BY id");
        query.addBindValue(moduleId);
        ok = query.exec();
        while (ok && query.next())
            links.append({query.value(0).toInt(), query.value(1).toInt()});
        query.finish();
        const int firstSection {links.isEmpty() ? -1 : links.first().second};
        // La première association garde le module d'origine
        for (qsizetype i {1}; ok && i < links.size(); ++i) {
            const auto [linkId, sectionId] {links[i]};
            query.prepare("INSERT INTO module (nom) SELECT nom FROM module WHERE id = ?");
            query.addBindValue(moduleId);
            ok = query.exec();
            const int newId {query.lastInsertId().toInt()};
            if (ok) {
                query.prepare("UPDATE section_module SET module_id = ? WHERE id = ?");
                query.addBindValue(newId);
                query.addBindValue(linkId);
                ok = query.exec();
            }
            // Même section (deux semestres) : impossible de répartir les séances, elles restent
            if (ok && sectionId != firstSection) {
                query.prepare(R"(
                    UPDATE seance SET module_id = ?
                    WHERE module_id = ? AND id IN (
                        SELECT a.seance_id FROM absence a
                        JOIN etudiant e ON e.id = a.etudiant_id
                        WHERE e.section_id = ?)
                )");
                query.addBindValue(newId);
                query.addBindValue(moduleId);
                query.addBindValue(sectionId);
                ok = query.exec();
            }
        }
        if (!ok)
            qWarning() << "Erreur séparation du module" << moduleId << ":" << query.lastError().text();
    }

    ok = ok && execAll({"PRAGMA user_version = 2"}) && m_db.commit();
    if (!ok) {
        m_db.rollback();
    }
    return ok;
}

bool SqliteConnection::upgradeToV3() {
    QSqlQuery query;
    QStringList stmts;

    // Doublons éventuels (aucune contrainte jusqu'ici) : garder de préférence la présence saisie,
    // puis celle qui a une note, puis la plus récente
    if (query.exec("SELECT COUNT(*) - COUNT(DISTINCT seance_id || '-' || etudiant_id) FROM absence")
        && query.next() && query.value(0).toInt() > 0) {
        qWarning() << "Absences en double supprimées :" << query.value(0).toInt();
    }
    query.finish();
    stmts << QString("CREATE TABLE absence_new %1").arg(columnsOf("absence"))
          << QString(R"(
                INSERT INTO absence_new (id, seance_id, etudiant_id, presence_id, note)
                SELECT id, seance_id, etudiant_id, presence_id, note
                FROM (SELECT *, ROW_NUMBER() OVER (
                          PARTITION BY seance_id, etudiant_id
                          ORDER BY presence_id = %1, note IS NULL, id DESC) AS rang
                      FROM absence)
                WHERE rang = 1
             )").arg(PresenceId::Unmarked)
          << "DROP TABLE absence"
          << "ALTER TABLE absence_new RENAME TO absence";

    // Tables jamais utilisées par l'application : supprimées seulement si elles sont vides
    bool unused {true};
    const QStringList tables {m_db.tables()};
    for (const QString &table : {QString("enseignant_module"), QString("enseignant")}) {
        if (!tables.contains(table))
            continue;
        if (!query.exec(QString("SELECT EXISTS(SELECT 1 FROM %1)").arg(table)) || !query.next())
            return false;
        unused = unused && !query.value(0).toBool();
        query.finish();
    }
    if (unused) {
        stmts << "DROP TABLE IF EXISTS enseignant_module"
              << "DROP TABLE IF EXISTS enseignant";
    } else {
        qWarning() << "Tables enseignant et enseignant_module conservées : elles contiennent des données";
    }

    stmts << "PRAGMA user_version = 3";

    // Clés étrangères désactivées pendant la reconstruction (hors transaction), comme en version 1
    query.exec("PRAGMA foreign_keys = OFF");
    const bool ok {m_db.transaction() && execAll(stmts) && m_db.commit()};
    if (!ok) {
        m_db.rollback();
    }
    query.exec("PRAGMA foreign_keys = ON");
    return ok;
}

bool SqliteConnection::upgradeToV4() {
    QSqlQuery query;
    QStringList stmts;

    // Série des séances répétées. Séances existantes : même module, type, horaire, durée et jour de
    // la semaine
    QStringList columns;
    query.exec("PRAGMA table_info(seance)");
    while (query.next())
        columns << query.value(1).toString();
    query.finish();
    if (!columns.contains("serie_id")) {
        stmts << "ALTER TABLE seance ADD COLUMN serie_id INTEGER"
              << R"(
            UPDATE seance SET serie_id = g.premiere
            FROM (SELECT module_id, type_id, heure_debut, duree, strftime('%w', date) AS jour, MIN(id) AS premiere
                  FROM seance GROUP BY 1, 2, 3, 4, 5 HAVING COUNT(*) > 1) g
            WHERE seance.module_id = g.module_id AND seance.type_id = g.type_id
              AND seance.heure_debut = g.heure_debut AND seance.duree = g.duree
              AND strftime('%w', seance.date) = g.jour
        )";
    }
    stmts << c_indexes;
    stmts << "PRAGMA user_version = 4";

    const bool ok {m_db.transaction() && execAll(stmts) && m_db.commit()};
    if (!ok) {
        m_db.rollback();
    }
    return ok;
}

// ---------------------------------------------------------------- Data store

SqliteDataStore::SqliteDataStore()
    : m_sections{m_ctx}, m_modules{m_ctx}, m_courseTypes{m_ctx},
      m_presences{m_ctx}, m_students{m_ctx}, m_sessions{m_ctx},
      m_absences{m_ctx}, m_statistics{m_ctx}
{}

bool SqliteDataStore::transaction(const std::function<bool()> &work) {
    return sqliteTransaction(m_ctx, work);
}
