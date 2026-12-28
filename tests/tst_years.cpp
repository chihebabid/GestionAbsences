#include "absencedatabasemanager.h"
#include "misc.h"
#include "testenvironment.h"
#include <QSignalSpy>

using test::scalar;

class TestYears : public QObject {
    Q_OBJECT
private:
    static QString file(int year) {
        const QString dir {QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)};
        return QDir(dir).filePath(QString("abs_%1_%2.db").arg(year).arg(year + 1));
    }
private slots:
    void init() {
        dal::dataStore().connection().close();
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).removeRecursively();
        am::dbInfo.dbName.clear();
        QSettings().clear();
    }

    void newYearCopiesStructure() {
        AbsenceDatabaseManager manager;
        QSignalSpy ready(&manager, &AbsenceDatabaseManager::databaseReady);
        QSignalSpy errors(&manager, &AbsenceDatabaseManager::errorOccurred);
        manager.createDatabase();
        QCOMPARE(ready.count(), 1);
        const int year {manager.getCurrentEducationYear().constFirst().toInt()};
        QVERIFY(QFile::exists(file(year)));
        auto &store {dal::dataStore()};
        QVERIFY(store.sections().insert("A") && store.sections().insert("B"));
        QVERIFY(store.modules().addToSection("Algorithmique", 1, year, 1));
        QVERIFY(store.modules().addToSection("Réseaux", 1, year, 2));
        QVERIFY(store.modules().addToSection("Algorithmique", 2, year, 1));
        QVERIFY(store.students().insert({0, "E1", "Un", "Test", ""}, 1));

        // L'année existe déjà : refus, la base reste ouverte
        QVERIFY(manager.newYearInfo(year)["exists"].toBool());
        QVERIFY(!manager.createNewYear(year, true, true));
        QCOMPARE(errors.count(), 1);
        QCOMPARE(store.students().findBySection(1).size(), 1);

        const QVariantMap info {manager.newYearInfo(year + 1)};
        QVERIFY(!info["exists"].toBool());
        QCOMPARE(info["sections"].toInt(), 2);
        QCOMPARE(info["modules"].toInt(), 3);
        QVERIFY(manager.createNewYear(year + 1, true, true));
        QCOMPARE(manager.getEducationYear().constFirst().toInt(), year + 1);
        QCOMPARE(store.sections().findAll().size(), 2);
        QCOMPARE(scalar(QString("SELECT COUNT(*) FROM section_module WHERE annee_id = %1").arg(year + 1)).toInt(), 3);
        QCOMPARE(scalar("SELECT COUNT(*) FROM etudiant").toInt(), 0);

        // Sections seules
        manager.closeDatabase();
        QVERIFY(manager.createNewYear(year + 2, true, false));
        QCOMPARE(scalar("SELECT COUNT(*) FROM section").toInt(), 2);
        QCOMPARE(scalar("SELECT COUNT(*) FROM module").toInt(), 0);
        QCOMPARE(manager.recentDatabases().size(), 3);
    }

    void backupAndReopen() {
        AbsenceDatabaseManager manager;
        QSignalSpy infos(&manager, &AbsenceDatabaseManager::infoOccurred);
        QSignalSpy errors(&manager, &AbsenceDatabaseManager::errorOccurred);
        manager.createDatabase();
        QVERIFY(dal::dataStore().sections().insert("A"));
        const QString copy {test::path("abs_2026_2027_sauvegarde_2026-12-28-101500.db")};
        test::answerFileDialog(copy);
        manager.backupDatabase();
        QCOMPARE(infos.count(), 1);
        manager.openRecentDatabase(copy);
        QVERIFY(errors.isEmpty());
        QCOMPARE(manager.getEducationYear().constFirst().toInt(), 2026);
        QCOMPARE(dal::dataStore().sections().findAll().size(), 1);
    }

    void openingErrorsKeepCurrentDatabase() {
        AbsenceDatabaseManager manager;
        QSignalSpy errors(&manager, &AbsenceDatabaseManager::errorOccurred);
        manager.createDatabase();
        QVERIFY(dal::dataStore().sections().insert("A"));
        const QString current {am::dbInfo.dbName};
        // Absente, mal nommée, puis illisible
        manager.openRecentDatabase(test::path("abs_2020_2021.db"));
        QVERIFY(test::write(test::path("notes.db"), "x"));
        manager.openRecentDatabase(test::path("notes.db"));
        QVERIFY(test::write(test::path("abs_2021_2022.db"), QByteArray(4096, 'x')));
        manager.openRecentDatabase(test::path("abs_2021_2022.db"));
        QCOMPARE(errors.count(), 3);
        QVERIFY(manager.isOpen());
        QCOMPARE(am::dbInfo.dbName, current);
        QCOMPARE(dal::dataStore().sections().findAll().size(), 1);
    }
};

ABSENCES_TEST_MAIN(TestYears)
#include "tst_years.moc"
