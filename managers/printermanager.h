// New canonical header: PrinterManager
#ifndef PRINTERMANAGER_H
#define PRINTERMANAGER_H
#include "misc.h"
#include "absencemodel.h"
#include <QObject>
#include <QTextDocument>
#include <QtPrintSupport/QPrinter>
#include <QPainter>

class PrinterManager : public QObject
{
    Q_OBJECT
public:
    PrinterManager();
    Q_INVOKABLE void startPrinting(const QString &);
    void imprimerAbsenceSeance();
    void imprimerSynthese();
    void exporterSyntheseCsv();
    // Statistiques : en-tête (titre, lignes d'information) puis une image par bloc
    // (QImage ou résultat de grabToImage), en A4 paysage. Faux si annulé ou en cas d'erreur
    Q_INVOKABLE bool exporterStatistiquesPdf(const QString &titre, const QStringList &infos,
                                             const QVariantList &images);
    // Bilan de l'étudiant sur tous les modules du semestre. Faux si annulé ou en cas d'erreur
    Q_INVOKABLE bool exporterFicheEtudiant(int studentId, int semestre, const QString &annee);
    // Classeur Excel : une feuille par module de la section pour le semestre, tous types de séances.
    // Faux si annulé ou en cas d'erreur
    Q_INVOKABLE bool exporterSectionXlsx(int sectionId, int semestre, const QString &section);
    void setModel(QObject *);
signals:
    void s_printAbsence();
    void s_printSynthese();
    void s_exportCsv();
    // Résultat des exports, affiché par Main.qml
    void errorOccurred(const QString &message);
    void infoOccurred(const QString &title, const QString &message);
private:
    template<typename... Args>
    void drawFormattedText(int x, int y, const QString& format, const Args&... args);
    bool preprint(const QString &);
    // Ouvre le PDF choisi dans preprint(), le termine ; signale le résultat à l'utilisateur
    bool beginPdf();
    bool endPdf();
    QPrinter m_printer;
    QPainter m_painter;
    QObject* m_model = nullptr;
};

#endif // PRINTERMANAGER_H


