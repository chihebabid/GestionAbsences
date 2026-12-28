#include "absencemodel.h"
#include "agendamodel.h"
#include "statisticsmodel.h"
#include "studentmanager.h"
#include "studentreport.h"
#include "summarytablemodel.h"
#include "testenvironment.h"
#include <QClipboard>
#include <QSignalSpy>
#include <algorithm>

class TestRates : public QObject {
    Q_OBJECT
private:
    // Séance passée du module 1 ; states : présence de chaque étudiant, dans l'ordre
    static int addPast(int daysAgo, int duration, const QList<int> &states, int moduleId = 1) {
        auto &store {dal::dataStore()};
        const int id {store.sessions().insert(moduleId, 1, QDate::currentDate().addDays(-daysAgo), "08:00", duration)};
        store.absences().insertMissing(id);
        for (qsizetype i {}; i < states.size(); ++i)
            test::exec(QString("UPDATE absence SET presence_id = %1 WHERE seance_id = %2 AND etudiant_id = %3").arg(states[i]).arg(id).arg(i + 1));
        return id;
    }
private slots:
    void init() {
        QVERIFY(test::freshDatabase());
        auto &store {dal::dataStore()};
        QVERIFY(store.sections().insert("A"));
        QVERIFY(store.modules().addToSection("Algorithmique", 1, 2026, 1));
        QVERIFY(store.modules().addToSection("Réseaux", 1, 2026, 1));
        QVERIFY(store.students().insert({0, "E1", "Un", "Test", "un@example.com"}, 1));
        QVERIFY(store.students().insert({0, "E2", "Deux", "Test", ""}, 1));
    }

    void rate_data() {
        QTest::addColumn<bool>("hourly");
        QTest::addColumn<int>("latePerAbsence");
        QTest::addColumn<double>("expected");
        // Étudiant 1 : une absence de 180 min, trois retards et une présence de 60 min
        QTest::newRow("séances") << false << 0 << 100. * 1 / 5;
        QTest::newRow("séances, 3 retards = 1 absence") << false << 3 << 100. * 2 / 5;
        QTest::newRow("heures") << true << 0 << 100. * 180 / 420;
        QTest::newRow("heures, 3 retards = 1 absence") << true << 3 << 100. * 240 / 420;
    }
    void rate() {
        QFETCH(const bool, hourly);
        QFETCH(const int, latePerAbsence);
        QFETCH(const double, expected);
        addPast(5, 180, {PresenceId::Absent});
        for (int day : {4, 3, 2})
            addPast(day, 60, {PresenceId::Late});
        addPast(1, 60, {PresenceId::Present});
        // Sans effet sur le taux : séance justifiée ailleurs, séance sans appel, séance à venir
        addPast(6, 60, {});
        addPast(-3, 60, {});
        Preferences::instance().save({{"hourly", hourly}, {"latePerAbsence", latePerAbsence}});

        // Même taux dans la Synthèse, les Statistiques et la fiche de l'étudiant
        SummaryTableModel summary;
        summary.loadAbsencesListForModule(1, {1, 2, 3, 4});
        const auto &students {summary.getStudentList()};
        const auto student {std::find_if(students.begin(), students.end(), [](const StudentAbsence &s) { return s.id == 1; })};
        QVERIFY(student != students.end());
        QCOMPARE(summary.absencePercentage(*student), expected);
        StatisticsModel statistics;
        for (const QVariant &row : statistics.studentStats(1, 1, 1)) {
            if (row.toMap()["id"] == 1)
                QCOMPARE(row.toMap()["rate"].toDouble(), expected);
        }
        QCOMPARE(statistics.moduleStats(1, 1).constFirst().toMap()["rate"].toDouble(), expected);
        QCOMPARE(statistics.sectionStats(1).constFirst().toMap()["rate"].toDouble(), expected);
        QCOMPARE(statistics.overview(1, 1, 1)["rate"].toDouble(), expected);
        const auto report {StudentReport::build(1, 1)};
        QVERIFY(report);
        QCOMPARE(Preferences::instance().absenceRate(report->total), expected);
        QCOMPARE(report->details.size(), 4);
        QVERIFY(!StudentReport::build(999, 1));
    }

    void unmarkedAndExcusedDoNotCount() {
        // Étudiant 2 : une absence, une absence justifiée, deux séances non pointées pour lui
        addPast(4, 60, {PresenceId::Present, PresenceId::Absent});
        addPast(3, 60, {PresenceId::Present, PresenceId::Excused});
        addPast(2, 60, {PresenceId::Present, PresenceId::Unmarked});
        addPast(1, 60, {PresenceId::Present, PresenceId::Unmarked});
        const auto report {StudentReport::build(2, 1)};
        QCOMPARE(Preferences::instance().absenceRate(report->total), 50.);
        QCOMPARE(report->total.excused, 1);
    }

    void thresholdsStayOrdered() {
        auto &preferences {Preferences::instance()};
        QCOMPARE(preferences.warningThreshold(), 15);
        QCOMPARE(preferences.criticalThreshold(), 30);
        preferences.save({{"warningThreshold", 90}, {"criticalThreshold", 20}});
        QCOMPARE(preferences.criticalThreshold(), 91);
    }

    void alerts() {
        AgendaModel agenda;
        const int id {addPast(1, 90, {})};
        QCOMPARE(agenda.missingSessions().size(), 1);
        QVERIFY(agenda.criticalStudents().isEmpty());
        QCOMPARE(dal::dataStore().absences().setPresenceForSession(id, PresenceId::Absent, PresenceId::Unmarked), 2);
        QVERIFY(agenda.missingSessions().isEmpty());
        const QVariantList critical = agenda.criticalStudents();
        QCOMPARE(critical.size(), 2);
        QVERIFY(critical.constFirst().toMap()["recent"].toBool());
        // Seuil dépassé depuis plus d'une semaine : plus signalé comme récent
        QVERIFY(test::exec(QString("UPDATE seance SET date = '%1'").arg(QDate::currentDate().addDays(-20).toString(Qt::ISODate))));
        QVERIFY(!agenda.criticalStudents().constFirst().toMap()["recent"].toBool());
    }

    void rollCall() {
        const int id {addPast(0, 90, {})};
        AbsenceModel model;
        QSignalSpy counts(&model, &AbsenceModel::countsChanged);
        model.loadEtudiantsForSeance(id);
        QCOMPARE(model.unmarkedCount(), 2);
        QVERIFY(model.setPresence(0, PresenceId::Late));
        QCOMPARE(model.markUnmarked(PresenceId::Present), 1);
        QCOMPARE(model.lateCount(), 1);
        QCOMPARE(model.presentCount(), 1);
        QVERIFY(model.resetPresences());
        QCOMPARE(model.unmarkedCount(), 2);
        QCOMPARE(test::scalar("SELECT COUNT(*) FROM absence WHERE presence_id <> 1").toInt(), 0);
        QVERIFY(counts.count() >= 3);
    }

    void warningMails() {
        addPast(1, 90, {PresenceId::Absent, PresenceId::Absent});
        SummaryTableModel summary;
        summary.loadAbsencesListForModule(1, {1, 2, 3, 4});
        QCOMPARE(summary.mailsAbove(30), QStringList{"un@example.com"});
        QCOMPARE(summary.withoutMailAbove(30).size(), 1);
        QCOMPARE(summary.copyMailsAbove(30), 1);
        QCOMPARE(QGuiApplication::clipboard()->text(), "un@example.com");
        // Personne au-dessus du seuil : le presse-papiers n'est pas vidé
        QCOMPARE(summary.copyMailsAbove(100), 0);
        QCOMPARE(QGuiApplication::clipboard()->text(), "un@example.com");
    }

    void studentEdition() {
        StudentManager manager;
        QSignalSpy errors(&manager, &StudentManager::sError);
        manager.fetchForSection(1);
        manager.updateStudent(1, 0, "  ");
        manager.updateStudent(1, 1, "");
        QCOMPARE(errors.count(), 2);
        manager.updateStudent(1, 1, "  Nouveau ");
        QCOMPARE(errors.count(), 2);
        QCOMPARE(dal::dataStore().students().find(1)->lastName, "Nouveau");
        QVERIFY(!manager.addStudent(1, "", "Sans numéro", "", ""));
        QVERIFY(!manager.addStudent(1, "E2", "Numéro déjà pris", "", ""));
        QVERIFY(manager.addStudent(1, " E3 ", "Trois", "", ""));
        QCOMPARE(test::scalar("SELECT COUNT(*) FROM etudiant WHERE inscri = 'E3'").toInt(), 1);
    }
};

ABSENCES_TEST_MAIN(TestRates)
#include "tst_rates.moc"
