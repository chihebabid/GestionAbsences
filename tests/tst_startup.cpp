#include "testenvironment.h"
#include <QDate>
#include <QProcess>

// Démarre l'application dans un environnement isolé, sans base puis avec une base
class TestStartup : public QObject {
    Q_OBJECT
private slots:
    void start_data() {
        QTest::addColumn<bool>("withDatabase");
        QTest::addColumn<QString>("theme");
        QTest::newRow("premier lancement") << false << "light";
        QTest::newRow("base ouverte") << true << "light";
        QTest::newRow("thème sombre") << true << "dark";
    }
    void start() {
        QFETCH(const bool, withDatabase);
        QFETCH(const QString, theme);
        const QString home {test::path(QTest::currentDataTag())};
        const QString data {home + "/data/EnhanceTech/GestionAbsences"};
        QVERIFY(QDir().mkpath(data) && QDir().mkpath(home + "/config/EnhanceTech"));
        QVERIFY(test::write(home + "/config/EnhanceTech/GestionAbsences.conf", "[preferences]\ntheme=" + theme.toLatin1() + "\n"));
        if (withDatabase) {
            const QDate today {QDate::currentDate()};
            const int year {today.month() <= 8 ? today.year() - 1 : today.year()};
            auto &store {dal::dataStore()};
            QVERIFY(store.connection().create(QString("%1/abs_%2_%3.db").arg(data).arg(year).arg(year + 1)));
            QVERIFY(store.sections().insert("A"));
            QVERIFY(store.modules().addToSection("Algorithmique", 1, year, 1));
            QVERIFY(store.students().insert({0, "E1", "Un", "Test", ""}, 1));
            const int id {store.sessions().insert(1, 1, today.addDays(-1), "08:00", 90)};
            QCOMPARE(store.absences().insertMissing(id), 1);
            store.connection().close();
        }

        QProcess app;
        auto env {QProcessEnvironment::systemEnvironment()};
        env.insert("XDG_DATA_HOME", home + "/data");
        env.insert("XDG_CONFIG_HOME", home + "/config");
        env.insert("QT_QPA_PLATFORM", "offscreen");
        env.insert("QT_FORCE_STDERR_LOGGING", "1");
        env.insert("QT_LOGGING_RULES", "default.debug=true");
        app.setProcessEnvironment(env);
        app.setProcessChannelMode(QProcess::MergedChannels);
        app.start(APP_PATH, QStringList{});
        QVERIFY(app.waitForStarted());
        // L'application doit rester ouverte
        const bool closed {app.waitForFinished(4000)};
        if (!closed) {
            app.kill();
            app.waitForFinished();
        }
        const QString output {QString::fromUtf8(app.readAll())};
        QVERIFY2(!closed, qPrintable(output));
        QVERIFY2(!output.contains("qrc:") && !output.contains("Error"), qPrintable(output));
        QCOMPARE(output.contains("DB Name"), withDatabase);
    }
};

ABSENCES_TEST_MAIN(TestStartup)
#include "tst_startup.moc"
