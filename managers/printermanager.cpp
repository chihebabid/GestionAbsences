#include "presencemodel.h"
#include "summarytablemodel.h"
#include "printermanager.h"
#include "xlsxwriter.h"
#include "datastore.h"
#include "preferences.h"
#include "studentreport.h"
#include <QPrintDialog>
#include <QFileDialog>
#include <QFileInfo>
#include <QPainter>
#include <QImage>
#include <QDate>
#include <QSaveFile>
#include <QTextStream>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <numeric>

namespace {
    // Image d'un bloc : QImage, ou résultat de grabToImage (propriété image)
    QImage toImage(const QVariant &value) {
        if (QObject *grab = value.value<QObject*>())
            return grab->property("image").value<QImage>();
        return value.value<QImage>();
    }

    // Au moins une page, même pour une liste vide
    int pageCount(const qsizetype rows, const int linesPerPage) {
        return std::max(1, static_cast<int>(std::ceil(static_cast<double>(rows) / linesPerPage)));
    }

    // Largeurs des colonnes (en pixels) réparties sur tableWidth, proportionnelles à weights
    QVector<int> columnWidths(const QVector<int> &weights, const int tableWidth) {
        const int total {std::accumulate(weights.cbegin(), weights.cend(), 0)};
        QVector<int> widths;
        for (const int weight : weights)
            widths << tableWidth * weight / total;
        return widths;
    }
}

PrinterManager::PrinterManager() {}



void PrinterManager::imprimerAbsenceSeance() {
    AbsenceModel* model = qobject_cast<AbsenceModel*>(m_model);
    if (!model) {
        qDebug() << "Erreur de conversion dynamique...";
        return;
    }

    const auto& seance = model->getSeance()->getSelectedSession();
    QString heureFin {am::calculateEndTime(seance.start,seance.duration.toInt())};


    PresenceModel presence;
    presence.loadFromDatabase();

    if (!preprint("Absences.pdf")) {
        return;
    }

    // Polices
    const QFont normalFont("Times", 10);
    const QFont boldFont("Times", 10, QFont::Bold);
    const QFont titleFont("Times", 16, QFont::Bold);

    // Métriques
    QFontMetrics titleMetrics(titleFont);
    QFontMetrics normalMetrics(normalFont);
    const int lineHeight = normalMetrics.height() + 5;
    const int titleHeight = titleMetrics.height() + 10;

    const QStringList headers = {"N° Inscription", "Nom", "Prénom", "Présence"};
    const auto& liste = model->getListeEtudiants();

    // Obtenir les dimensions réelles de la zone imprimable
    QRectF pageRect = m_printer.pageRect(QPrinter::DevicePixel);
    const int pageWidth = pageRect.width();
    const int pageHeight = pageRect.height();
    const int marginLeft = pageRect.left();
    const int marginTop = pageRect.top();
    // Dimensions des colonnes : tableau sur toute la largeur, entre les marges
    const QVector<int> colWidths {columnWidths({120, 180, 180, 100}, pageWidth - 2 * marginLeft)};

    // Calculer l'espace utilisable
    const int headerHeight = titleHeight + (4 * lineHeight); // Titre + 4 lignes d'info
    const int footerHeight = lineHeight;
    const int usableHeight = pageHeight - headerHeight - footerHeight;
    const int linesPerPage = std::max(1, (usableHeight / lineHeight) - 4);
    const int totalPages = pageCount(liste.size(), linesPerPage);


    if (!beginPdf())
        return;

    int page = 1;
    int y = marginTop;

    auto printHeader = [&]() {
        y = marginTop;

        // Titre centré
        m_painter.setFont(titleFont);
        QString titre = "Liste des absences";
        int titreWidth = titleMetrics.horizontalAdvance(titre);
        m_painter.drawText((pageWidth - titreWidth)/2, y + titleMetrics.ascent(), titre);
        y += titleHeight;

        // Infos séance
        m_painter.setFont(boldFont);
        m_painter.drawText(marginLeft, y + normalMetrics.ascent(), "Section : ");
        m_painter.setFont(normalFont);
        m_painter.drawText(marginLeft + 70, y + normalMetrics.ascent(), seance.section);
        y += lineHeight;

        m_painter.setFont(boldFont);
        m_painter.drawText(marginLeft, y + normalMetrics.ascent(), "Module : ");
        m_painter.setFont(normalFont);
        m_painter.drawText(marginLeft + 70, y + normalMetrics.ascent(), seance.module + " (" + seance.type + ")");
        y += lineHeight;

        m_painter.setFont(boldFont);
        m_painter.drawText(marginLeft, y + normalMetrics.ascent(), "Date : ");
        m_painter.setFont(normalFont);
        m_painter.drawText(marginLeft + 70, y + normalMetrics.ascent(), seance.date + " de " + seance.start + " à " + heureFin);
        y += 2 * lineHeight;

        // En-tête tableau avec alignement gauche pour les 3 premières colonnes
        m_painter.setFont(boldFont);
        int x = marginLeft;
        for (int i = 0; i < headers.size(); ++i) {
            QRect cellRect(x, y, colWidths[i], lineHeight);
            m_painter.fillRect(cellRect, QColor("#f0f0f0"));
            m_painter.drawRect(cellRect);

            // Alignement différent selon la colonne
            Qt::Alignment align = (i < 3) ? Qt::AlignLeft | Qt::AlignVCenter : Qt::AlignCenter;
            m_painter.drawText(cellRect.adjusted(5, 0, -5, 0), align, headers[i]);
            x += colWidths[i];
        }
        y += lineHeight;
        // Les lignes et le pied de page ne sont pas en gras
        m_painter.setFont(normalFont);
    };

    printHeader();

    if (liste.isEmpty()) {
        m_painter.setFont(normalFont);
        m_painter.drawText(marginLeft, y + normalMetrics.ascent(), "Aucun étudiant pour cette séance.");
    }

    for (int i = 0; i < liste.size(); ++i) {
        if (i > 0 && i % linesPerPage == 0) {
            // Pied de page
            QString footer = QString("Page %1 / %2").arg(page).arg(totalPages);
            m_painter.drawText((pageWidth - normalMetrics.horizontalAdvance(footer))/2,
                             pageHeight - 10,
                             footer);

            m_printer.newPage();
            page++;
            y = marginTop;
            printHeader();
        }

        const auto& e = liste[i];
        QStringList values = {e.inscri, e.nom, e.prenom, presence.getLabelById(e.presence)};
        int x = marginLeft;
        for (int j = 0; j < values.size(); ++j) {
            QRect cellRect(x, y, colWidths[j], lineHeight);
            m_painter.drawRect(cellRect);

            Qt::Alignment align = Qt::AlignCenter;
            if (j == 1 || j == 2)
                align = Qt::AlignVCenter | Qt::AlignLeft;

            m_painter.drawText(cellRect.adjusted(5, 0, -5, 0), align, values[j]);
            x += colWidths[j];
        }
        y += lineHeight;
    }

    // Dernier pied de page
    QString footer = QString("Page %1 / %2").arg(page).arg(totalPages);
    m_painter.drawText((pageWidth - normalMetrics.horizontalAdvance(footer))/2,
                     pageHeight - 10,
                     footer);

    endPdf();
}




bool PrinterManager::preprint(const QString &file_name) {
    QString filePath = QFileDialog::getSaveFileName(nullptr, "Exporter en PDF",file_name, "Fichiers PDF (*.pdf)");
    if (filePath.isEmpty())
        return false;
    if (!filePath.endsWith(".pdf", Qt::CaseInsensitive))
        filePath += ".pdf";

    // Configuration de l'imprimante
    m_printer.setOutputFormat(QPrinter::PdfFormat);
    m_printer.setOutputFileName(filePath);
    m_printer.setDocName(QFileInfo(filePath).completeBaseName());
    m_printer.setPageSize(QPageSize::A4);
    m_printer.setPageOrientation(QPageLayout::Portrait);
    m_printer.setFullPage(false); // Important pour respecter les marges


    QPageLayout layout = m_printer.pageLayout();
    layout.setUnits(QPageLayout::Point);
    layout.setMargins(QMarginsF(20, 20, 20, 20));
    m_printer.setPageLayout(layout);
    return true;

}

bool PrinterManager::beginPdf() {
    if (m_painter.begin(&m_printer))
        return true;
    emit errorOccurred("Impossible d'écrire le fichier :\n" + m_printer.outputFileName());
    return false;
}

bool PrinterManager::endPdf() {
    if (m_painter.end() && m_printer.printerState() != QPrinter::Error) {
        emit infoOccurred("Export PDF", "Fichier enregistré :\n" + m_printer.outputFileName());
        return true;
    }
    emit errorOccurred("L'export PDF a échoué :\n" + m_printer.outputFileName());
    return false;
}

void PrinterManager::setModel(QObject *m) {
    m_model=m;
}



void PrinterManager::startPrinting(const QString &s) {
    if (s=="absence")
        emit s_printAbsence();
    else if (s=="synthese")
        emit s_printSynthese();
    else if (s=="csv")
        emit s_exportCsv();
}

void PrinterManager::imprimerSynthese() {
    SummaryTableModel * model = qobject_cast<SummaryTableModel*>(m_model);
    if (!model) {
        qDebug() << "Erreur de conversion dynamique...";
        return;
    }
    if (!preprint("Synthese.pdf")) {
        return;
    }
    const am::Info_t _info {model->getCurrentInfo()};

    // Polices
    const QFont normalFont("Times", 10);
    const QFont boldFont("Times", 10, QFont::Bold);
    const QFont titleFont("Times", 16, QFont::Bold);

    // Métriques
    QFontMetrics titleMetrics(titleFont);
    QFontMetrics normalMetrics(normalFont);
    const int lineHeight = normalMetrics.height() + 5;
    const int titleHeight = titleMetrics.height() + 10;

    const QStringList headers = {"N° Inscription", "Nom", "Prénom", "# des absences","% des absences"};
    const auto& liste = model->getStudentList();


    QRectF pageRect = m_printer.pageRect(QPrinter::DevicePixel);
    const int pageWidth = pageRect.width();
    const int pageHeight = pageRect.height();
    const int marginLeft = pageRect.left();
    const int marginTop = pageRect.top();
    // Dimensions des colonnes : tableau sur toute la largeur, entre les marges
    const QVector<int> colWidths {columnWidths({90, 160, 160, 115, 115}, pageWidth - 2 * marginLeft)};

    // Calculer l'espace utilisable
    const int headerHeight = titleHeight + (4 * lineHeight); // Titre + 4 lignes d'info
    const int footerHeight = lineHeight;
    const int usableHeight = pageHeight - headerHeight - footerHeight;
    // Deux lignes de plus réservées pour la règle de calcul et la légende "J"
    const int linesPerPage = std::max(1, (usableHeight / lineHeight) - 6);
    const int totalPages = pageCount(liste.size(), linesPerPage);


    if (!beginPdf())
        return;

    int page = 1;
    int y = marginTop;


    auto printHeader = [&]() {
        y = marginTop;
        m_painter.setFont(normalFont);
        drawFormattedText(marginLeft, y + normalMetrics.ascent(),"%B%N", "Date d'impression : ",QDate::currentDate().toString("dd/MM/yyyy"));
        y +=  2*lineHeight;

        m_painter.setFont(titleFont);
        QString titre = "Synthèse des absences";
        int titreWidth = titleMetrics.horizontalAdvance(titre);
        m_painter.drawText((pageWidth - titreWidth)/2, y + titleMetrics.ascent(), titre);
        y += titleHeight;

        m_painter.setFont(boldFont);
        m_painter.drawText(marginLeft, y + normalMetrics.ascent(), "Semestre : ");
        m_painter.setFont(normalFont);
        m_painter.drawText(marginLeft + 70, y + normalMetrics.ascent(), QString::number(_info.semestre));
        y +=  lineHeight;

        // Infos séance
        m_painter.setFont(boldFont);
        m_painter.drawText(marginLeft, y + normalMetrics.ascent(), "Section : ");
        m_painter.setFont(normalFont);
        m_painter.drawText(marginLeft + 70, y + normalMetrics.ascent(), _info.section);
        y += lineHeight;

        m_painter.setFont(boldFont);
        m_painter.drawText(marginLeft, y + normalMetrics.ascent(), "Module : ");
        m_painter.setFont(normalFont);
        m_painter.drawText(marginLeft + 70, y + normalMetrics.ascent(), _info.module+" ( "+model->getCourseTypeList()+ " )" );
        y += lineHeight;

        drawFormattedText(marginLeft + 70, y + normalMetrics.ascent(),"%B%N%B%N", QString::number(model->nbSessions()), " séance(s) "
                                                                                                                        "effectuée(s) / "
                                                                                                                        "",
                                                                                                                        QString::number
                                                                                                                        (model->nbTotalSessions()), " séance(s) planifiée(s)");
        y += lineHeight;
        m_painter.setFont(normalFont);
        m_painter.drawText(marginLeft + 70, y + normalMetrics.ascent(), Preferences::instance().rateDefinition());
        y += lineHeight;
        QString legende {"J : absences justifiées, non comptées dans le pourcentage"};
        if (Preferences::instance().latePerAbsence() > 0)
            legende += " ; R : retards";
        if (model->nbUnmarkedSessions() > 0)
            legende += QString(" ; %1 séance(s) passée(s) non pointée(s), non comptée(s)").arg(model->nbUnmarkedSessions());
        m_painter.drawText(marginLeft + 70, y + normalMetrics.ascent(), legende);
        y += lineHeight;


        m_painter.setFont(boldFont);
        int x = marginLeft;
        for (int i {}; i < headers.size(); ++i) {
            QRect cellRect(x, y, colWidths[i], lineHeight);
            m_painter.fillRect(cellRect, QColor("#f0f0f0"));
            m_painter.drawRect(cellRect);

            // Alignement différent selon la colonne
            Qt::Alignment align = (i < 3) ? Qt::AlignLeft | Qt::AlignVCenter : Qt::AlignCenter;
            m_painter.drawText(cellRect.adjusted(5, 0, -5, 0), align, headers[i]);
            x += colWidths[i];
        }
        y += lineHeight;
        // Les lignes et le pied de page ne sont pas en gras
        m_painter.setFont(normalFont);
    };

    printHeader();

    if (liste.isEmpty()) {
        m_painter.setFont(normalFont);
        m_painter.drawText(marginLeft, y + normalMetrics.ascent(), "Aucun étudiant pour ce module.");
    }

    for (int i {}; i < liste.size(); ++i) {
        if (i > 0 && i % linesPerPage == 0) {
            // Pied de page
            QString footer = QString("Page %1 / %2").arg(page).arg(totalPages);
            m_painter.drawText((pageWidth - normalMetrics.horizontalAdvance(footer))/2,
                               pageHeight - 10,
                               footer);

            m_printer.newPage();
            page++;
            y = marginTop;
            printHeader();
        }

        const auto& e = liste[i];
        const QString absences {model->absenceText(e)};
        QStringList values = {e.inscri, e.lastName, e.firstName, absences,QString::number(model->absencePercentage(e),'f',2)+" %"};
        int x = marginLeft;
        for (int j = 0; j < values.size(); ++j) {
            QRect cellRect(x, y, colWidths[j], lineHeight);
            m_painter.drawRect(cellRect);

            Qt::Alignment align = Qt::AlignCenter;
            if (j == 1 || j == 2)
                align = Qt::AlignVCenter | Qt::AlignLeft;

            m_painter.drawText(cellRect.adjusted(5, 0, -5, 0), align, values[j]);
            x += colWidths[j];
        }
        y += lineHeight;
    }

    // Dernier pied de page
    QString footer = QString("Page %1 / %2").arg(page).arg(totalPages);
    m_painter.drawText((pageWidth - normalMetrics.horizontalAdvance(footer))/2,
                       pageHeight - 10,
                       footer);


    endPdf();
}

void PrinterManager::exporterSyntheseCsv() {
    SummaryTableModel * model = qobject_cast<SummaryTableModel*>(m_model);
    if (!model) {
        qDebug() << "Erreur de conversion dynamique...";
        return;
    }
    QString filePath = QFileDialog::getSaveFileName(nullptr, "Exporter en CSV", "Synthese.csv", "Fichiers CSV (*.csv)");
    if (filePath.isEmpty())
        return;
    if (!filePath.endsWith(".csv", Qt::CaseInsensitive))
        filePath += ".csv";

    // Valeur protégée pour le CSV (séparateur, guillemets)
    auto champ = [](QString v) {
        if (v.contains(';') || v.contains('"') || v.contains('\n'))
            v = '"' + v.replace("\"", "\"\"") + '"';
        return v;
    };

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        emit errorOccurred("Impossible d'écrire le fichier :\n" + filePath);
        return;
    }
    QTextStream out(&file);
    // Point-virgule et BOM UTF-8 : ouverture directe dans Excel en français
    out.setGenerateByteOrderMark(true);
    const am::Info_t info {model->getCurrentInfo()};
    out << "Section;" << champ(info.section) << "\n"
        << "Module;" << champ(info.module) << " (" << model->getCourseTypeList() << ")\n"
        << "Séances effectuées;" << model->nbSessions() << ";Séances planifiées;" << model->nbTotalSessions()
        << ";Séances passées non pointées;" << model->nbUnmarkedSessions() << "\n"
        << champ(Preferences::instance().rateDefinition()) << "\n\n";
    out << "N° Inscription;Nom;Prénom;E-mail;Absences;Absences justifiées;% des absences;Retards;Heures d'absence\n";
    for (const auto &e : model->getStudentList()) {
        out << champ(e.inscri) << ';' << champ(e.lastName) << ';' << champ(e.firstName) << ';'
            << champ(e.mail) << ';' << e.nbAbsences << ';' << e.nbJustified << ';'
            << QLocale(QLocale::French).toString(model->absencePercentage(e), 'f', 2) << ';'
            << e.tally.late << ';' << QLocale(QLocale::French).toString(e.tally.absentMinutes / 60.0, 'f', 2) << "\n";
    }
    out.flush();
    if (!file.commit()) {
        emit errorOccurred("Erreur d'écriture du fichier :\n" + filePath);
        return;
    }
    emit infoOccurred("Export CSV", "Fichier enregistré :\n" + filePath);
}

bool PrinterManager::exporterSectionXlsx(int sectionId, int semestre, const QString &section) {
    auto &store {dal::dataStore()};
    const QList<Module> modules {store.modules().findBySection(sectionId, semestre)};
    if (modules.isEmpty()) {
        emit errorOccurred("Aucun module à exporter pour cette section et ce semestre.");
        return false;
    }
    QString name {QString("Absences_%1_S%2.xlsx").arg(section).arg(semestre)};
    name.replace(QRegularExpression("[\\\\/:*?\"<>|\\s]"), "_");
    QString filePath = QFileDialog::getSaveFileName(nullptr, "Exporter en Excel", name, "Classeurs Excel (*.xlsx)");
    if (filePath.isEmpty())
        return false;
    if (!filePath.endsWith(".xlsx", Qt::CaseInsensitive))
        filePath += ".xlsx";

    using am::Cell, am::CellStyle;
    const Preferences &preferences {Preferences::instance()};
    const QDate today {QDate::currentDate()};
    QList<int> types;
    for (const CourseType &t : store.courseTypes().findAll())
        types << t.id;
    QList<am::Sheet> sheets;
    for (const Module &m : modules) {
        am::Sheet sheet {m.nom, {}, {18, 22, 22, 32, 12, 12, 12, 12, 12, 16}};
        const int past {store.sessions().count(m.id, types, today)};
        const int marked {store.sessions().count(m.id, types, today, true)};
        sheet.rows << QList<Cell>{{"Section"}, {section}}
                   << QList<Cell>{{"Module"}, {m.nom}}
                   << QList<Cell>{{"Semestre"}, {semestre}}
                   << QList<Cell>{{"Séances effectuées"}, {marked}}
                   << QList<Cell>{{"Séances planifiées"}, {store.sessions().count(m.id, types)}}
                   << QList<Cell>{{"Séances sans appel"}, {past - marked}}
                   << QList<Cell>{{"Situation au"}, {today.toString("dd/MM/yyyy")}}
                   << QList<Cell>{{preferences.rateDefinition()}}
                   << QList<Cell>{};
        QList<Cell> header;
        for (const char *title : {"N° Inscription", "Nom", "Prénom", "E-mail", "Présences", "Absences", "Justifiées",
                                  "Retards", "% absences", "Heures d'absence"})
            header << Cell{QString(title), CellStyle::Header};
        sheet.rows << header;
        for (const StudentAbsence &e : store.absences().summarize(m.id, types, today)) {
            sheet.rows << QList<Cell>{{e.inscri}, {e.lastName}, {e.firstName}, {e.mail}, {e.tally.present}, {e.nbAbsences},
                                      {e.nbJustified}, {e.tally.late}, {preferences.absenceRate(e.tally), CellStyle::Decimal},
                                      {e.tally.absentMinutes / 60.0, CellStyle::Decimal}};
        }
        sheets << sheet;
    }

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly) || file.write(am::writeXlsx(sheets)) < 0 || !file.commit()) {
        emit errorOccurred("Impossible d'écrire le fichier :\n" + filePath);
        return false;
    }
    emit infoOccurred("Export Excel", QString("%1 module(s) exporté(s) :\n").arg(sheets.size()) + filePath);
    return true;
}

template<typename... Args>
void PrinterManager::drawFormattedText(int x, int y, const QString& format, const Args&... args) {
    QStringList argStrings = { QString("%1").arg(args)... };

    QFont normalFont = m_painter.font();
    QFont boldFont = normalFont;
    boldFont.setBold(true);

    QFontMetrics normalMetrics(normalFont);
    QFontMetrics boldMetrics(boldFont);


    QStringList segments = format.split(QRegularExpression("%[BN]"), Qt::KeepEmptyParts);
    QStringList placeholders;
    QRegularExpression placeholderRegex("%[BN]");
    QRegularExpressionMatchIterator it = placeholderRegex.globalMatch(format);
    while (it.hasNext()) {
        placeholders << it.next().captured(0);
    }


    if (placeholders.size() != argStrings.size()) {
        qWarning() << "drawFormattedText: Mismatch between placeholders (" << placeholders.size()
        << ") and arguments (" << argStrings.size() << ")";
        return;
    }

    // Draw each segment
    int currentX = x;

    int argIndex = 0;

    for (const QString segment : segments) {
        if (!segment.isEmpty()) {
            m_painter.setFont(normalFont);
            m_painter.drawText(currentX, y , segment);
            currentX += normalMetrics.horizontalAdvance(segment);
        }

        if (argIndex < placeholders.size()) {
            const QString& placeholder = placeholders[argIndex];
            const QString& argText = argStrings[argIndex];
            if (placeholder == "%B") {
                m_painter.setFont(boldFont);
                m_painter.drawText(currentX, y , argText);
                currentX += boldMetrics.horizontalAdvance(argText);
            } else if (placeholder == "%N") {
                m_painter.setFont(normalFont);
                m_painter.drawText(currentX, y, argText);
                currentX += normalMetrics.horizontalAdvance(argText);
            }
            argIndex++;
        }
    }
}



bool PrinterManager::exporterStatistiquesPdf(const QString &titre, const QStringList &infos,
                                             const QVariantList &images) {
    if (!preprint("Statistiques.pdf"))
        return false;
    m_printer.setPageOrientation(QPageLayout::Landscape);
    m_printer.setDocName(titre);

    // Polices
    const QFont normalFont("Times", 10);
    const QFont titleFont("Times", 16, QFont::Bold);

    if (!beginPdf())
        return false;

    const QRectF pageRect = m_printer.pageRect(QPrinter::DevicePixel);
    const qreal pageWidth = pageRect.width();
    const qreal pageHeight = pageRect.height();
    // Les métriques suivent la résolution de l'imprimante
    m_painter.setFont(normalFont);
    const QFontMetricsF normalMetrics(m_painter.fontMetrics());
    const qreal lineHeight = normalMetrics.height() + 4;
    const qreal footerHeight = lineHeight * 1.5;
    const qreal spacing = lineHeight / 2;

    // Pagination : chaque bloc tient sur une page (réduit si nécessaire)
    QList<int> pageOfBlock;
    {
        m_painter.setFont(titleFont);
        qreal y = m_painter.fontMetrics().height() + 10 + infos.size() * lineHeight + spacing;
        int page = 1;
        for (const QVariant &v : images) {
            const QImage image = toImage(v);
            const qreal maxHeight = pageHeight - footerHeight;
            qreal height = image.isNull() ? 0 : pageWidth * image.height() / image.width();
            height = std::min(height, maxHeight);
            if (y + height > maxHeight && y > 0) {
                ++page;
                y = 0;
            }
            pageOfBlock << page;
            y += height + spacing;
        }
    }
    const int totalPages = pageOfBlock.isEmpty() ? 1 : pageOfBlock.last();

    auto drawFooter = [&](int page) {
        m_painter.setFont(normalFont);
        const QString footer = QString("Page %1 / %2").arg(page).arg(totalPages);
        m_painter.drawText(QRectF(0, pageHeight - footerHeight, pageWidth, footerHeight),
                           Qt::AlignHCenter | Qt::AlignBottom, footer);
    };

    // En-tête
    qreal y = 0;
    m_painter.setFont(titleFont);
    const qreal titleHeight = m_painter.fontMetrics().height() + 10;
    m_painter.drawText(QRectF(0, y, pageWidth, titleHeight), Qt::AlignHCenter | Qt::AlignTop, titre);
    y += titleHeight;
    m_painter.setFont(normalFont);
    for (const QString &info : infos) {
        m_painter.drawText(QRectF(0, y, pageWidth, lineHeight), Qt::AlignLeft | Qt::AlignVCenter, info);
        y += lineHeight;
    }
    y += spacing;

    // Blocs
    int page = 1;
    m_painter.setRenderHint(QPainter::SmoothPixmapTransform);
    for (int i {}; i < images.size(); ++i) {
        const QImage image = toImage(images[i]);
        if (image.isNull())
            continue;
        if (pageOfBlock[i] != page) {
            drawFooter(page);
            m_printer.newPage();
            ++page;
            y = 0;
        }
        const qreal maxHeight = pageHeight - footerHeight;
        QSizeF size(pageWidth, pageWidth * image.height() / image.width());
        if (size.height() > maxHeight)
            size.scale(pageWidth, maxHeight, Qt::KeepAspectRatio);
        m_painter.drawImage(QRectF(QPointF((pageWidth - size.width()) / 2, y), size), image);
        y += size.height() + spacing;
    }
    drawFooter(page);

    return endPdf();
}

bool PrinterManager::exporterFicheEtudiant(int studentId, int semestre, const QString &annee) {
    const auto report {StudentReport::build(studentId, semestre)};
    if (!report) {
        emit errorOccurred("Étudiant introuvable.");
        return false;
    }
    const StudentRecord &student {report->student};
    const QString name {(student.lastName + " " + student.firstName).trimmed()};
    if (!preprint(QString("Fiche_%1_S%2.pdf").arg(QString(name).replace(QRegularExpression("[/\\\\:*?\"<>|\\s]+"), "_")).arg(semestre)))
        return false;
    m_printer.setDocName("Fiche étudiant - " + name);
    if (!beginPdf())
        return false;

    // Polices
    const QFont normalFont("Times", 10);
    const QFont boldFont("Times", 10, QFont::Bold);
    const QFont titleFont("Times", 16, QFont::Bold);

    const QRectF pageRect = m_printer.pageRect(QPrinter::DevicePixel);
    const int marginLeft = pageRect.left();
    const int marginTop = pageRect.top();
    const int tableWidth = pageRect.width() - 2 * marginLeft;
    m_painter.setFont(boldFont);
    const int lineHeight = m_painter.fontMetrics().height() + 5;
    // Bas de la zone utile, au-dessus du pied de page
    const int bottom = pageRect.height() - 2 * lineHeight;
    int page {1};
    int y {marginTop};

    auto footer = [&]() {
        m_painter.setFont(normalFont);
        m_painter.drawText(QRect(marginLeft, bottom + lineHeight / 2, tableWidth, lineHeight), Qt::AlignLeft, name + " - n° " + student.inscri);
        m_painter.drawText(QRect(marginLeft, bottom + lineHeight / 2, tableWidth, lineHeight), Qt::AlignRight, QString("Page %1").arg(page));
    };
    auto newPage = [&]() {
        footer();
        m_printer.newPage();
        ++page;
        y = marginTop;
    };
    // Texte sur toute la largeur, sur plusieurs lignes si nécessaire
    auto drawText = [&](const QFont &font, const QString &text, const int flags) {
        m_painter.setFont(font);
        const QRect needed {m_painter.boundingRect(QRect(marginLeft, y, tableWidth, bottom), flags | Qt::TextWordWrap, text)};
        if (y + needed.height() > bottom)
            newPage();
        m_painter.setFont(font);
        m_painter.drawText(QRect(marginLeft, y, tableWidth, needed.height()), flags | Qt::TextWordWrap, text);
        y += std::max(needed.height(), lineHeight);
    };
    // Tableau : l'en-tête est répété en haut de chaque page, les textes trop longs sont coupés
    auto drawTable = [&](const QStringList &headers, const QVector<int> &weights, const QSet<int> &leftColumns,
                         const QList<QStringList> &rows, const bool lastRowBold) {
        const QVector<int> widths {columnWidths(weights, tableWidth)};
        auto drawRow = [&](const QStringList &values, const bool header, const bool bold) {
            m_painter.setFont(bold ? boldFont : normalFont);
            const QFontMetrics metrics {m_painter.fontMetrics()};
            int x {marginLeft};
            for (int i {}; i < values.size(); ++i) {
                const QRect cell(x, y, widths[i], lineHeight);
                if (header)
                    m_painter.fillRect(cell, QColor("#f0f0f0"));
                m_painter.drawRect(cell);
                m_painter.drawText(cell.adjusted(4, 0, -4, 0), (leftColumns.contains(i) ? Qt::AlignLeft : Qt::AlignHCenter) | Qt::AlignVCenter,
                                   metrics.elidedText(values[i], Qt::ElideRight, widths[i] - 8));
                x += widths[i];
            }
            y += lineHeight;
        };
        // Au moins une ligne sous l'en-tête
        if (y + 2 * lineHeight > bottom)
            newPage();
        drawRow(headers, true, true);
        for (int i {}; i < rows.size(); ++i) {
            if (y + lineHeight > bottom) {
                newPage();
                drawRow(headers, true, true);
            }
            drawRow(rows[i], false, lastRowBold && i == rows.size() - 1);
        }
        y += lineHeight / 2;
    };

    const Preferences &preferences {Preferences::instance()};
    auto percent = [](const double rate) { return QLocale(QLocale::French).toString(rate, 'f', 1) + " %"; };

    // Identité
    drawText(titleFont, "Fiche individuelle d'assiduité", Qt::AlignHCenter);
    y += lineHeight / 2;
    drawText(boldFont, name, Qt::AlignLeft);
    drawText(normalFont, "N° d'inscription : " + student.inscri, Qt::AlignLeft);
    drawText(normalFont, "Section : " + student.section, Qt::AlignLeft);
    if (!student.mail.trimmed().isEmpty())
        drawText(normalFont, "E-mail : " + student.mail.trimmed(), Qt::AlignLeft);
    drawText(normalFont, QString("Année universitaire %1, semestre %2. Situation au %3").arg(annee).arg(semestre)
                             .arg(QDate::currentDate().toString("dd/MM/yyyy")), Qt::AlignLeft);
    y += lineHeight / 2;

    // Bilan par module
    drawText(boldFont, "Bilan par module", Qt::AlignLeft);
    auto tallyRow = [&](const QString &label, const PresenceTally &t) {
        return QStringList{label, QString::number(t.marked()), QString::number(t.present), QString::number(t.absent),
                           QString::number(t.excused), QString::number(t.late), StudentReport::hours(t.absentMinutes),
                           percent(preferences.absenceRate(t))};
    };
    QList<QStringList> rows;
    if (report->modules.isEmpty()) {
        drawText(normalFont, "Aucun module pour ce semestre.", Qt::AlignLeft);
    } else {
        for (const StatRow &m : report->modules)
            rows << tallyRow(m.label, m.tally);
        rows << tallyRow("Total", report->total);
        drawTable({"Module", "Séances", "Présent", "Absent", "Justifié", "Retard", "Heures abs.", "Taux"},
                  {200, 58, 58, 55, 58, 52, 75, 60}, {0}, rows, true);
        drawText(normalFont, preferences.rateDefinition() + ". Seules les séances dont l'appel a été fait sont comptées.", Qt::AlignLeft);
        drawText(normalFont, QString("Seuil d'alerte : %1 %. Seuil critique : %2 %.").arg(preferences.warningThreshold())
                                 .arg(preferences.criticalThreshold()), Qt::AlignLeft);
    }
    y += lineHeight / 2;

    // Détail des absences et retards
    drawText(boldFont, "Absences et retards", Qt::AlignLeft);
    if (report->details.isEmpty()) {
        drawText(normalFont, "Aucune absence ni aucun retard.", Qt::AlignLeft);
    } else {
        rows.clear();
        for (const AbsenceDetail &d : report->details) {
            rows << QStringList{QDate::fromString(d.date, "yyyy-MM-dd").toString("dd/MM/yyyy"),
                                d.start + " - " + am::calculateEndTime(d.start, d.duration), d.module, d.type, d.presence, d.note};
        }
        drawTable({"Date", "Horaire", "Module", "Type", "État", "Justification"}, {75, 85, 160, 50, 60, 150}, {2, 5}, rows, false);
    }
    footer();
    return endPdf();
}
