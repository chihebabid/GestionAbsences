#include "absencedatabasemanager.h"
#include "absencemodel.h"
#include "icalendar.h"
#include "printermanager.h"
#include "sessionmodel.h"
#include "studentmanager.h"
#include "summarytablemodel.h"
#include "testenvironment.h"
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTimeZone>
#include <QUrl>

class TestExchange : public QObject {
    Q_OBJECT
private slots:
    void init() {
        QVERIFY(test::freshDatabase());
        auto &store {dal::dataStore()};
        QVERIFY(store.sections().insert("A"));
        QVERIFY(store.modules().addToSection("Algo; bases, \"C++\" & <Qt>", 1, 2026, 1));
        QVERIFY(store.modules().addToSection("Réseaux", 1, 2026, 1));
        QVERIFY(store.students().insert({0, "E1", "Étudiant", "Zoé", "zoe@example.com"}, 1));
        const int id {store.sessions().insert(1, 1, QDate::currentDate().addDays(-1), "08:30", 90)};
        QCOMPARE(store.absences().insertMissing(id), 1);
        QVERIFY(store.absences().setPresence(1, PresenceId::Absent));
    }

    // ------------------------------------------------------------ CSV

    void csvPreview() {
        const QString content {"Inscription;Nom;Prénom;E-mail\n"
                               "N1;Zaïdi;Hélène;h@example.com\n"    // 2 : valide
                               "N2;;Ali;\n"                         // 3 : nom manquant
                               ";Sans;Numéro;\n"                    // 4 : numéro manquant
                               "E1;Déjà;Inscrit;\n"                 // 5 : déjà dans la base
                               "N1;Doublon;Fichier;\n"              // 6 : en double
                               "N3;\"Point;virgule\";Omar;\n"       // 7 : valide
                               "N4;Deux\n"                          // 8 : colonne manquante
                               ";;;\n"};                            // Ignorée
        for (const bool windows : {false, true}) {
            const QString file {test::path("liste.csv")};
            QVERIFY(test::write(file, windows ? content.toLatin1() : content.toUtf8()));
            StudentManager manager;
            const QVariantMap preview {manager.previewCsv(QUrl::fromLocalFile(file))};
            QCOMPARE(preview["error"].toString(), "");
            QCOMPARE(preview["valid"].toInt(), 2);
            const QVariantList rows = preview["rows"].toList();
            QList<int> invalid;
            for (const QVariant &row : rows) {
                if (!row.toMap()["error"].toString().isEmpty())
                    invalid << row.toMap()["line"].toInt();
            }
            QCOMPARE(invalid, (QList<int>{3, 4, 5, 6, 8}));
            QCOMPARE(rows[0].toMap()["nom"].toString(), "Zaïdi");
            QCOMPARE(rows[5].toMap()["nom"].toString(), "Point;virgule");
        }
        // L'aperçu n'enregistre rien
        QCOMPARE(dal::dataStore().students().findBySection(1).size(), 1);
    }

    void csvImport() {
        const QString file {test::path("liste.csv")};
        QVERIFY(test::write(file, "id,nom,prenom,mail\nN1,A,B,\nN2,C,D,\n,erreur,,\n"));
        StudentManager manager;
        QSignalSpy errors(&manager, &StudentManager::sError);
        manager.previewCsv(QUrl::fromLocalFile(file));
        QVERIFY(manager.importPreview(1));
        QCOMPARE(dal::dataStore().students().findBySection(1).size(), 3);
        // Un numéro pris entre l'aperçu et l'import annule tout
        QVERIFY(test::write(file, "id,nom,prenom,mail\nN3,A,B,\nN4,C,D,\n"));
        manager.previewCsv(QUrl::fromLocalFile(file));
        QVERIFY(dal::dataStore().students().insert({0, "N4", "Entre", "Temps", ""}, 1));
        QVERIFY(!manager.importPreview(1));
        QCOMPARE(errors.count(), 1);
        QCOMPARE(dal::dataStore().students().findBySection(1).size(), 4);
        QVERIFY(!manager.previewCsv(QUrl::fromLocalFile(test::path("absent.csv")))["error"].toString().isEmpty());
    }

    // ------------------------------------------------------------ iCalendar

    void icsExport() {
        const QDate day {QDate::currentDate().addDays(-1)};
        AbsenceDatabaseManager manager;
        const QString file {test::path("seances.ics")};
        QVERIFY(manager.writeCalendar(file, -1));
        const QByteArray raw {test::read(file)};
        for (const QByteArray &line : raw.split('\n'))
            QVERIFY2(line.isEmpty() || (line.endsWith('\r') && line.size() <= 76), line.constData());
        const QString text {QString::fromUtf8(raw).remove("\r\n ")};
        QCOMPARE(text.count("BEGIN:VEVENT"), 1);
        const QDateTime start {QDateTime(day, QTime(8, 30), QTimeZone::systemTimeZone()).toUTC()};
        QVERIFY(text.contains("DTSTART:" + start.toString("yyyyMMdd'T'HHmmss'Z'") + "\r\n"));
        QVERIFY(text.contains("DTEND:" + start.addSecs(90 * 60).toString("yyyyMMdd'T'HHmmss'Z'") + "\r\n"));
        QVERIFY(text.contains("SUMMARY:Algo\\; bases\\, \"C++\" & <Qt> (Cours) - A\r\n"));
        QVERIFY(!text.contains("SEQUENCE:-"));
        // Aucune donnée personnelle
        QVERIFY(!text.contains("Zo") && !text.contains("example.com"));
        QVERIFY(!manager.writeCalendar(test::path("dossier/absent/x.ics"), -1));
    }

    void icsImport() {
        const QByteArray data {
            "\xEF\xBB\xBF" "BEGIN:VCALENDAR\r\nVERSION:2.0\r\n"
            "BEGIN:VEVENT\r\nDTSTART;VALUE=DATE:20270309\r\nDTEND;VALUE=DATE:20270310\r\n"
            "SUMMARY:F\xC3\xAAte (annonce\\, officielle)\r\nEND:VEVENT\r\n"
            // Vacances sur plusieurs jours : la fin est exclue
            "BEGIN:VEVENT\r\nDTSTART;VALUE=DATE:20261213\r\nDTEND;VALUE=DATE:20261228\r\nSUMMARY:Hiver\r\nEND:VEVENT\r\n"
            // Chaque année, titre sur deux lignes
            "BEGIN:VEVENT\r\nDTSTART;VALUE=DATE:20200114\r\nRRULE:FREQ=YEARLY\r\nSUMMARY:Jour\r\n n\xC3\xA9" "e\r\nEND:VEVENT\r\n"
            // Répétition terminée, puis cours à heure fixe, puis annulé
            "BEGIN:VEVENT\r\nDTSTART;VALUE=DATE:20200203\r\nRRULE:FREQ=YEARLY;COUNT=3\r\nSUMMARY:Finie\r\nEND:VEVENT\r\n"
            "BEGIN:VEVENT\r\nDTSTART;TZID=\"a:b\":20270405T083000\r\nDTEND;TZID=\"a:b\":20270405T100000\r\nSUMMARY:Cours\r\nEND:VEVENT\r\n"
            "BEGIN:VEVENT\r\nDTSTART;VALUE=DATE:20270506\r\nSTATUS:CANCELLED\r\nSUMMARY:Annul\xC3\xA9\r\nEND:VEVENT\r\n"
            "BEGIN:VEVENT\r\nDTSTART;VALUE=DATE:20270530\r\nDESCRIPTION:Observance\r\nSUMMARY:M\xC3\xA8res\r\nEND:VEVENT\r\n"
            "END:VCALENDAR\r\n"};
        const auto result {am::readICalendar(data, QDate(2026, 9, 1), QDate(2027, 8, 31))};
        QVERIFY(result.valid);
        QStringList days;
        for (const auto &d : result.days)
            days << d.day.from.toString("ddMMyy") + "-" + d.day.to.toString("ddMMyy") + " " + d.day.label + (d.observance ? " *" : "");
        QCOMPARE(days, (QStringList{"131226-271226 Hiver", "140127-140127 Journée",
                                    "090327-090327 Fête (annonce, officielle)", "300527-300527 Mères *"}));
        QCOMPARE(result.timed, 1);
        QCOMPARE(result.outside, 1);
        QVERIFY(!am::readICalendar("texte quelconque", QDate(2026, 9, 1), QDate(2027, 8, 31)).valid);
    }

    // ------------------------------------------------------------ PDF, CSV et Excel

    void documents() {
        PrinterManager printer;
        QSignalSpy infos(&printer, &PrinterManager::infoOccurred);
        QSignalSpy errors(&printer, &PrinterManager::errorOccurred);

        SummaryTableModel summary;
        summary.loadAbsencesListForModule(1, {1, 2, 3, 4});
        printer.setModel(&summary);
        test::answerFileDialog(test::path("synthese.pdf"));
        printer.imprimerSynthese();
        QVERIFY(test::read(test::path("synthese.pdf")).startsWith("%PDF"));
        test::answerFileDialog(test::path("synthese.csv"));
        printer.exporterSyntheseCsv();
        QVERIFY(QString::fromUtf8(test::read(test::path("synthese.csv"))).contains("Étudiant"));

        SessionModel sessions;
        sessions.setFilter(1, 1, 1);
        sessions.setSelectedIndex(0);
        AbsenceModel absences {nullptr, &sessions};
        absences.loadEtudiantsForSeance(sessions.getId(0));
        printer.setModel(&absences);
        test::answerFileDialog(test::path("appel.pdf"));
        printer.imprimerAbsenceSeance();
        QVERIFY(test::read(test::path("appel.pdf")).startsWith("%PDF"));

        // Fiche : semestre avec modules, puis sans
        for (const int semestre : {1, 2}) {
            const QString file {test::path(QString("fiche%1.pdf").arg(semestre))};
            test::answerFileDialog(file);
            QVERIFY(printer.exporterFicheEtudiant(1, semestre, "2026 - 2027"));
            QVERIFY(test::read(file).startsWith("%PDF"));
        }

        test::answerFileDialog(test::path("section.xlsx"));
        QVERIFY(printer.exporterSectionXlsx(1, 1, "A"));
        const QByteArray workbook {test::read(test::path("section.xlsx"))};
        QVERIFY(workbook.startsWith("PK"));
        // Un onglet par module (le classeur n'est pas compressé)
        QVERIFY(workbook.contains("xl/worksheets/sheet2.xml") && !workbook.contains("xl/worksheets/sheet3.xml"));
        QVERIFY(workbook.contains("&lt;Qt&gt;"));
        QVERIFY(errors.isEmpty());
        QCOMPARE(infos.count(), 6);
        QVERIFY(!printer.exporterSectionXlsx(1, 2, "A"));
        QCOMPARE(errors.count(), 1);
    }

    void documentErrors() {
        PrinterManager printer;
        QSignalSpy errors(&printer, &PrinterManager::errorOccurred);
        QSignalSpy infos(&printer, &PrinterManager::infoOccurred);
        const QString impossible {test::path("dossier/absent/x")};
        test::answerFileDialog(impossible + ".pdf");
        QVERIFY(!printer.exporterFicheEtudiant(1, 1, "2026 - 2027"));
        test::answerFileDialog(impossible + ".xlsx");
        QVERIFY(!printer.exporterSectionXlsx(1, 1, "A"));
        QCOMPARE(errors.count(), 2);
        // Annuler n'est pas une erreur
        test::answerFileDialog({});
        QVERIFY(!printer.exporterFicheEtudiant(1, 1, "2026 - 2027"));
        QCOMPARE(errors.count(), 2);
        QVERIFY(infos.isEmpty());
    }
};

ABSENCES_TEST_MAIN(TestExchange)
#include "tst_exchange.moc"
