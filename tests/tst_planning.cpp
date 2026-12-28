#include "holidays.h"
#include "sessionplanner.h"
#include "testenvironment.h"

using test::scalar;

class TestPlanning : public QObject {
    Q_OBJECT
private:
    SessionPlanner planner;
    static int sessionOn(const QString &date) {
        return scalar(QString("SELECT id FROM seance WHERE date = '%1'").arg(date)).toInt();
    }
private slots:
    // Section 1 (modules 1 et 2, deux étudiants)
    void init() {
        QVERIFY(test::freshDatabase());
        auto &store {dal::dataStore()};
        QVERIFY(store.sections().insert("A"));
        QVERIFY(store.modules().addToSection("Algorithmique", 1, 2026, 1));
        QVERIFY(store.modules().addToSection("Réseaux", 1, 2026, 1));
        QVERIFY(store.students().insert({0, "E1", "Un", "Test", ""}, 1));
        QVERIFY(store.students().insert({0, "E2", "Deux", "Test", ""}, 1));
    }

    void holidays_data() {
        QTest::addColumn<QDate>("date");
        QTest::addColumn<QString>("label");     // Vide : jour travaillé
        QTest::newRow("évacuation") << QDate(2026, 10, 15) << "vacuation";
        QTest::newRow("révolution") << QDate(2026, 12, 17) << "volution";
        QTest::newRow("indépendance") << QDate(2027, 3, 20) << "Ind";
        QTest::newRow("Aïd el-Fitr") << QDate(2027, 3, 10) << "Fitr";
        QTest::newRow("Aïd el-Idha") << QDate(2027, 5, 17) << "Idha";
        QTest::newRow("vacances de printemps") << QDate(2027, 3, 25) << "printemps";
        QTest::newRow("jour ordinaire") << QDate(2026, 11, 10) << "";
        QTest::newRow("14 janvier (n'est plus férié)") << QDate(2027, 1, 14) << "";
    }
    void holidays() {
        QFETCH(const QDate, date);
        QFETCH(const QString, label);
        const QString found {Preferences::instance().dayOffLabel(date)};
        QVERIFY2(label.isEmpty() ? found.isEmpty() : found.contains(label), qPrintable(found));
    }

    void customDaysOff() {
        auto &preferences {Preferences::instance()};
        // Un jour férié travaillé et une période de vacances saisie par l'utilisateur
        QVariantList days = preferences.holidays("Tunisie", 2026);
        for (QVariant &day : days) {
            QVariantMap map {day.toMap()};
            if (map["date"] == "15/10/2026")
                map["excluded"] = false;
            day = map;
        }
        preferences.save({{"holidays", days},
                          {"periods", QVariantList{QVariantMap{{"from", "02/11/2026"}, {"to", "08/11/2026"}, {"label", ""}}}}});
        QVERIFY(preferences.dayOffLabel({2026, 10, 15}).isEmpty());
        QCOMPARE(preferences.dayOffLabel({2026, 11, 5}), "Vacances");
        QVERIFY(!preferences.dayOffLabel({2026, 12, 17}).isEmpty());
        // Aucun pays : seules les périodes restent
        preferences.save({{"country", ""}});
        QVERIFY(preferences.dayOffLabel({2026, 12, 17}).isEmpty());
        QCOMPARE(preferences.dayOffLabel({2026, 11, 5}), "Vacances");
    }

    void weeklySessionsSkipDaysOff() {
        // Jeudis du 1er octobre au 31 décembre : 15/10 et 17/12 fériés, 24/12 en vacances
        QCOMPARE(planner.findDaysOff("01/10/2026", 14).size(), 3);
        QVERIFY(planner.addSession(1, 1, "01/10/2026", "08:00", 90, 14, true) > 0);
        QCOMPARE(scalar("SELECT COUNT(*) FROM seance").toInt(), 11);
        QCOMPARE(sessionOn("2026-10-15"), 0);
        QCOMPARE(scalar("SELECT COUNT(DISTINCT serie_id) FROM seance").toInt(), 1);
        QCOMPARE(scalar("SELECT COUNT(*) FROM absence WHERE presence_id = 1").toInt(), 22);
        // Aucune date possible
        QCOMPARE(planner.addSession(1, 1, "24/12/2026", "08:00", 90, 1, true), -1);
    }

    void singleSessionHasNoSeries() {
        const int id {planner.addSession(1, 1, "02/10/2026", "08:00", 60)};
        QVERIFY(id > 0);
        QCOMPARE(planner.seriesInfo(id)["total"].toInt(), 0);
        QCOMPARE(planner.removeSeries(id, false), -1);
    }

    void conflicts() {
        QVERIFY(planner.addSession(1, 1, "02/10/2026", "08:00", 90) > 0);
        // Autre module de la même section
        QCOMPARE(planner.findConflicts(2, "02/10/2026", "09:00", 60).size(), 1);
        QVERIFY(planner.findConflicts(2, "02/10/2026", "09:30", 60).isEmpty());
        QVERIFY(planner.findConflicts(2, "03/10/2026", "08:00", 90).isEmpty());
        // Une séance reprogrammée n'est pas en conflit avec elle-même
        QVERIFY(planner.findConflicts(1, "02/10/2026", "08:30", 90, 1, 1).isEmpty());
        // Autre section
        auto &store {dal::dataStore()};
        QVERIFY(store.sections().insert("B"));
        QVERIFY(store.modules().addToSection("Réseaux", 2, 2026, 1));
        QVERIFY(planner.findConflicts(3, "02/10/2026", "08:00", 90).isEmpty());
    }

    void rescheduleFollowingSessions() {
        const int first {planner.addSession(1, 1, "05/11/2026", "08:00", 90, 5)};
        const int third {sessionOn("2026-11-19")};
        const QVariantMap info {planner.seriesInfo(third)};
        QCOMPARE(info["total"].toInt(), 5);
        QCOMPARE(info["following"].toInt(), 3);
        // La série entière heurterait une séance isolée, la suite non
        QVERIFY(planner.addSession(2, 1, "06/11/2026", "10:00", 60) > 0);
        QCOMPARE(planner.findSeriesConflicts(first, "06/11/2026", "10:00", 60, false).size(), 1);
        QVERIFY(planner.findSeriesConflicts(third, "20/11/2026", "10:00", 60, true).isEmpty());
        QVERIFY(planner.rescheduleSeries(third, "20/11/2026", "10:00", 60, true));
        QCOMPARE(scalar("SELECT GROUP_CONCAT(date || heure_debut, ' ') FROM (SELECT * FROM seance WHERE module_id = 1 ORDER BY date)").toString(),
                 "2026-11-0508:00 2026-11-1208:00 2026-11-2010:00 2026-11-2710:00 2026-12-0410:00");
        QVERIFY(!planner.rescheduleSeries(third, "date invalide", "10:00", 60, true));
    }

    void removeSeries() {
        const int first {planner.addSession(1, 1, "05/11/2026", "08:00", 90, 5)};
        const int third {sessionOn("2026-11-19")};
        QCOMPARE(dal::dataStore().absences().setPresenceForSession(third, PresenceId::Absent, PresenceId::Unmarked), 2);
        QCOMPARE(planner.seriesInfo(third)["followingMarked"].toInt(), 1);
        QCOMPARE(planner.removeSeries(third, true), 3);
        QCOMPARE(scalar("SELECT COUNT(*) FROM absence").toInt(), 4);
        QCOMPARE(planner.removeSeries(first, false), 2);
        QCOMPARE(scalar("SELECT COUNT(*) FROM seance").toInt(), 0);
    }
};

ABSENCES_TEST_MAIN(TestPlanning)
#include "tst_planning.moc"
