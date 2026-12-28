#include "testenvironment.h"

using test::scalar;

namespace {
    // Schéma de la première version de l'application (user_version 0)
    const QStringList c_schemaV0 {
        "CREATE TABLE annee_universitaire (id INTEGER PRIMARY KEY, annee TEXT NOT NULL UNIQUE)",
        "CREATE TABLE section (id INTEGER PRIMARY KEY, nom TEXT NOT NULL UNIQUE)",
        "CREATE TABLE enseignant (id INTEGER PRIMARY KEY, nom TEXT NOT NULL, prenom TEXT)",
        "CREATE TABLE module (id INTEGER PRIMARY KEY, nom TEXT NOT NULL)",
        R"(CREATE TABLE section_module (id INTEGER PRIMARY KEY, section_id INTEGER NOT NULL, module_id INTEGER NOT NULL,
            annee_id INTEGER NOT NULL, semestre INTEGER NOT NULL CHECK(semestre IN (1, 2)),
            FOREIGN KEY(section_id) REFERENCES section(id), FOREIGN KEY(module_id) REFERENCES module(id),
            FOREIGN KEY(annee_id) REFERENCES annee_universitaire(id), UNIQUE(section_id, module_id, annee_id, semestre)))",
        R"(CREATE TABLE enseignant_module (id INTEGER PRIMARY KEY, enseignant_id INTEGER NOT NULL,
            section_module_id INTEGER NOT NULL, FOREIGN KEY(enseignant_id) REFERENCES enseignant(id),
            FOREIGN KEY(section_module_id) REFERENCES section_module(id), UNIQUE(enseignant_id, section_module_id)))",
        R"(CREATE TABLE etudiant (id INTEGER PRIMARY KEY, inscri TEXT NOT NULL UNIQUE, nom TEXT NOT NULL, prenom TEXT,
            mail TEXT NOT NULL, section_id INTEGER NOT NULL, FOREIGN KEY(section_id) REFERENCES section(id)))",
        "CREATE TABLE type_cours (id INTEGER PRIMARY KEY, libelle TEXT UNIQUE)",
        R"(CREATE TABLE seance (id INTEGER PRIMARY KEY, module_id INTEGER NOT NULL, type_id INTEGER NOT NULL,
            date TEXT NOT NULL, heure_debut TEXT NOT NULL, duree INTEGER NOT NULL,
            FOREIGN KEY(module_id) REFERENCES module(id), FOREIGN KEY(type_id) REFERENCES type_cours(id)))",
        "CREATE TABLE presence (id INTEGER PRIMARY KEY, nom TEXT NOT NULL)",
        R"(CREATE TABLE absence (id INTEGER PRIMARY KEY, seance_id INTEGER NOT NULL, etudiant_id INTEGER NOT NULL,
            presence_id INTEGER NOT NULL, date TEXT NOT NULL, FOREIGN KEY(seance_id) REFERENCES seance(id),
            FOREIGN KEY(etudiant_id) REFERENCES etudiant(id), FOREIGN KEY(presence_id) REFERENCES presence(id)))",
        "INSERT INTO type_cours VALUES (1, 'Cours'), (2, 'TD'), (3, 'TP'), (4, 'CI')",
        "INSERT INTO presence VALUES (1, ''), (2, 'Présent'), (3, 'Absent'), (4, 'Retard')",
        // Un module partagé par deux sections, comme le permettait cette version
        "INSERT INTO section VALUES (1, 'A'), (2, 'B')",
        "INSERT INTO module VALUES (1, 'Algorithmique')",
        "INSERT INTO section_module VALUES (1, 1, 1, 2024, 1), (2, 2, 1, 2024, 1)",
        "INSERT INTO etudiant VALUES (1, 'E1', 'Un', 'Test', '', 1), (2, 'E2', 'Deux', 'Test', '', 2)",
        // Séances 1 et 2 : même jour de la semaine, pour A ; séance 3 pour B
        R"(INSERT INTO seance VALUES (1, 1, 1, '2024-10-07', '08:00', 90), (2, 1, 1, '2024-10-14', '08:00', 90),
            (3, 1, 1, '2024-10-08', '10:00', 60))",
        // Séance 1 : présence en double ; dernière ligne : séance disparue
        R"(INSERT INTO absence VALUES (1, 1, 1, 3, '2024-10-07'), (2, 1, 1, 1, '2024-10-07'), (3, 2, 1, 2, '2024-10-14'),
            (4, 3, 2, 4, '2024-10-08'), (5, 99, 1, 3, '2024-10-08'))",
    };

    // Exécute des requêtes sur un fichier sans passer par l'application
    bool execOn(const QString &file, const QStringList &stmts) {
        bool ok {true};
        {
            auto db {QSqlDatabase::addDatabase("QSQLITE", "brut")};
            db.setDatabaseName(file);
            ok = db.open();
            QSqlQuery query(db);
            for (const QString &stmt : stmts) {
                if (ok && !query.exec(stmt)) {
                    qWarning() << stmt << query.lastError().text();
                    ok = false;
                }
            }
            query.finish();
            db.close();
        }
        QSqlDatabase::removeDatabase("brut");
        return ok;
    }

    void checkCurrentSchema() {
        QCOMPARE(scalar("PRAGMA user_version").toInt(), 4);
        QCOMPARE(scalar("PRAGMA foreign_keys").toInt(), 1);
        QCOMPARE(scalar("PRAGMA integrity_check").toString(), "ok");
        QCOMPARE(scalar("SELECT COUNT(*) FROM pragma_foreign_key_check").toInt(), 0);
        QCOMPARE(scalar("SELECT COUNT(*) FROM sqlite_master WHERE type = 'index' AND name LIKE 'idx_%'").toInt(), 5);
        QCOMPARE(scalar("SELECT COUNT(*) FROM pragma_table_info('absence') WHERE name = 'date'").toInt(), 0);
        QCOMPARE(scalar("SELECT COUNT(*) FROM pragma_table_info('seance') WHERE name = 'serie_id'").toInt(), 1);
    }
}

class TestDatabase : public QObject {
    Q_OBJECT
private slots:
    void newDatabase() {
        QVERIFY(test::freshDatabase());
        checkCurrentSchema();
        QCOMPARE(scalar("PRAGMA journal_mode").toString(), "wal");
        QCOMPARE(scalar("SELECT COUNT(*) FROM type_cours").toInt(), 4);
        QCOMPARE(scalar("SELECT COUNT(*) FROM presence").toInt(), 5);
    }

    void upgradeFromFirstVersion() {
        auto &connection {dal::dataStore().connection()};
        const QString file {test::path("v0.db")};
        QVERIFY(execOn(file, c_schemaV0));
        QVERIFY(connection.open(file));
        checkCurrentSchema();
        // Chaque section a désormais son module ; les séances suivent leurs étudiants
        QCOMPARE(scalar("SELECT COUNT(*) FROM module WHERE nom = 'Algorithmique'").toInt(), 2);
        QCOMPARE(scalar("SELECT GROUP_CONCAT(module_id) FROM seance WHERE id IN (1, 2)").toString(), "1,1");
        QCOMPARE(scalar("SELECT s.section_id FROM seance JOIN section_module s USING (module_id) WHERE seance.id = 3").toInt(), 2);
        // Le doublon garde la présence saisie, la séance disparue n'a plus d'absence
        QCOMPARE(scalar("SELECT GROUP_CONCAT(presence_id) FROM (SELECT presence_id FROM absence ORDER BY seance_id)").toString(), "3,2,4");
        // Séances hebdomadaires reconnues comme une série
        QCOMPARE(scalar("SELECT COUNT(*) FROM seance WHERE serie_id = 1").toInt(), 2);
        QVERIFY(scalar("SELECT serie_id FROM seance WHERE id = 3").isNull());
        QCOMPARE(scalar("SELECT COUNT(*) FROM sqlite_master WHERE name LIKE 'enseignant%'").toInt(), 0);
        QCOMPARE(scalar("SELECT nom FROM presence WHERE id = 5").toString(), "Justifié");
        // Une seconde ouverture ne change rien
        QVERIFY(connection.open(file));
        QCOMPARE(scalar("SELECT COUNT(*) FROM absence").toInt(), 3);
    }

    void upgradeKeepsUsedTeacherTables() {
        const QString file {test::path("enseignant.db")};
        QVERIFY(execOn(file, QStringList(c_schemaV0) << "INSERT INTO enseignant VALUES (1, 'Test', '')"));
        QVERIFY(dal::dataStore().connection().open(file));
        checkCurrentSchema();
        QCOMPARE(scalar("SELECT COUNT(*) FROM enseignant").toInt(), 1);
    }

    void upgradeFromIntermediateVersion_data() {
        QTest::addColumn<int>("version");
        QTest::newRow("version 2") << 2;
        QTest::newRow("version 3") << 3;
    }
    void upgradeFromIntermediateVersion() {
        QFETCH(const int, version);
        auto &store {dal::dataStore()};
        const QString name {QString("v%1.db").arg(version)};
        QVERIFY(test::freshDatabase(name));
        QVERIFY(store.sections().insert("A"));
        QVERIFY(store.modules().addToSection("Algorithmique", 1, 2026, 1));
        QVERIFY(store.students().insert({0, "E1", "Un", "Test", ""}, 1));
        const int session {store.sessions().insert(1, 1, QDate(2026, 10, 1), "08:00", 90)};
        QCOMPARE(store.absences().insertMissing(session), 1);
        QVERIFY(store.absences().setPresence(1, PresenceId::Excused));
        QVERIFY(store.absences().setNote(1, "Certificat"));
        // Retour au schéma de l'époque
        QStringList stmts {"DROP INDEX idx_seance_serie", "ALTER TABLE seance DROP COLUMN serie_id"};
        if (version == 2) {
            stmts << "CREATE TABLE ancienne (id INTEGER PRIMARY KEY, seance_id INTEGER NOT NULL, etudiant_id INTEGER NOT NULL, "
                     "presence_id INTEGER NOT NULL, date TEXT NOT NULL, note TEXT)"
                  << "INSERT INTO ancienne SELECT id, seance_id, etudiant_id, presence_id, '2026-10-01', note FROM absence"
                  << "DROP TABLE absence" << "ALTER TABLE ancienne RENAME TO absence";
        }
        stmts << QString("PRAGMA user_version = %1").arg(version);
        store.connection().close();
        QVERIFY(execOn(test::path(name), stmts));

        QVERIFY(store.connection().open(test::path(name)));
        checkCurrentSchema();
        QCOMPARE(scalar("SELECT presence_id || note FROM absence").toString(), "5Certificat");
    }

    void failedUpgradeLeavesDatabaseUntouched() {
        auto &connection {dal::dataStore().connection()};
        const QString file {test::path("incompatible.db")};
        QVERIFY(execOn(file, {"CREATE TABLE absence (id INTEGER PRIMARY KEY, autre TEXT)", "INSERT INTO absence VALUES (1, 'x')"}));
        const QByteArray before {test::read(file)};
        QVERIFY(!connection.open(file));
        QVERIFY(!connection.isOpen());
        QCOMPARE(test::read(file), before);
    }

    void unreadableFile() {
        auto &connection {dal::dataStore().connection()};
        QVERIFY(test::write(test::path("texte.db"), QByteArray(4096, 'x')));
        QVERIFY(!connection.open(test::path("texte.db")));
        QVERIFY(!connection.isOpen());
    }

    void constraints() {
        QVERIFY(test::freshDatabase());
        auto &store {dal::dataStore()};
        QVERIFY(store.sections().insert("A"));
        QVERIFY(store.modules().addToSection("Algorithmique", 1, 2026, 1));
        QVERIFY(store.students().insert({0, "E1", "Un", "Test", ""}, 1));
        QVERIFY(!store.students().insert({0, "E1", "Autre", "Test", ""}, 1));
        const int session {store.sessions().insert(1, 1, QDate(2026, 10, 1), "08:00", 90)};
        QCOMPARE(store.absences().insertMissing(session), 1);
        QCOMPARE(store.absences().insertMissing(session), 0);
        // Une seule absence par séance et étudiant
        QVERIFY(!store.absences().insert(session, 1, PresenceId::Absent));
        // Suppression en cascade ; une section avec des étudiants est protégée
        QVERIFY(!store.sections().remove(1));
        QVERIFY(store.sessions().remove(session));
        QCOMPARE(scalar("SELECT COUNT(*) FROM absence").toInt(), 0);
    }

    void failedModuleInsertLeavesNoOrphan() {
        QVERIFY(test::freshDatabase());
        auto &store {dal::dataStore()};
        QVERIFY(!store.modules().addToSection("Orphelin", 999, 2026, 1));
        QVERIFY(!store.lastError().isEmpty());
        QCOMPARE(scalar("SELECT COUNT(*) FROM module").toInt(), 0);
    }

    void backup() {
        QVERIFY(test::freshDatabase());
        auto &store {dal::dataStore()};
        QVERIFY(store.sections().insert("A"));
        const QString copy {test::path("copie.db")};
        QVERIFY(store.connection().backup(copy));
        // Remplacer une sauvegarde existante est possible, écraser la base ouverte non
        QVERIFY(store.connection().backup(copy));
        QVERIFY(!store.connection().backup(test::path("test.db")));
        QVERIFY(!QFile::exists(copy + ".part"));
        QVERIFY(store.connection().open(copy));
        QCOMPARE(store.sections().findAll().size(), 1);
        checkCurrentSchema();
    }
};

ABSENCES_TEST_MAIN(TestDatabase)
#include "tst_database.moc"
