#include "presencemodel.h"
#include "summarytablemodel.h"
#include "printermanager.h"
#include <QPrintDialog>
#include <QFileDialog>
#include <QPainter>
#include <QImage>
#include <QDate>
#include <QSaveFile>
#include <QTextStream>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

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

    // Dimensions des colonnes (en pixels)
    const QVector<int> colWidths = {120, 180, 180, 100};
    const QStringList headers = {"N° Inscription", "Nom", "Prénom", "Présence"};
    const auto& liste = model->getListeEtudiants();

    // Obtenir les dimensions réelles de la zone imprimable
    QRectF pageRect = m_printer.pageRect(QPrinter::DevicePixel);
    const int pageWidth = pageRect.width();
    const int pageHeight = pageRect.height();
    const int marginLeft = pageRect.left();
    const int marginTop = pageRect.top();

    // Calculer l'espace utilisable
    const int headerHeight = titleHeight + (4 * lineHeight); // Titre + 4 lignes d'info
    const int footerHeight = lineHeight;
    const int usableHeight = pageHeight - headerHeight - footerHeight;
    const int linesPerPage = std::max(1, (usableHeight / lineHeight) - 4);
    const int totalPages = pageCount(liste.size(), linesPerPage);


    if (!m_painter.begin(&m_printer)) {
        qDebug() << "Erreur lors de l'ouverture de l'imprimante";
        return;
    }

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

    m_painter.end();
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
    m_printer.setPageSize(QPageSize::A4);
    m_printer.setPageOrientation(QPageLayout::Portrait);
    m_printer.setFullPage(false); // Important pour respecter les marges


    QPageLayout layout = m_printer.pageLayout();
    layout.setUnits(QPageLayout::Point);
    layout.setMargins(QMarginsF(20, 20, 20, 20));
    m_printer.setPageLayout(layout);
    return true;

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

    // Dimensions des colonnes (en pixels)
    const QVector<int> colWidths = {90, 160, 160, 115,115};
    const QStringList headers = {"N° Inscription", "Nom", "Prénom", "# des absences","% des absences"};
    const auto& liste = model->getStudentList();


    QRectF pageRect = m_printer.pageRect(QPrinter::DevicePixel);
    const int pageWidth = pageRect.width();
    const int pageHeight = pageRect.height();
    const int marginLeft = pageRect.left();
    const int marginTop = pageRect.top();

    // Calculer l'espace utilisable
    const int headerHeight = titleHeight + (4 * lineHeight); // Titre + 4 lignes d'info
    const int footerHeight = lineHeight;
    const int usableHeight = pageHeight - headerHeight - footerHeight;
    // Une ligne de plus réservée pour la légende "J"
    const int linesPerPage = std::max(1, (usableHeight / lineHeight) - 5);
    const int totalPages = pageCount(liste.size(), linesPerPage);


    if (!m_painter.begin(&m_printer)) {
        qDebug() << "Erreur lors de l'ouverture de l'imprimante";
        return;
    }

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
        QString legende {"J : absences justifiées, non comptées dans le pourcentage"};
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
        QString absences {QString::number(e.nbAbsences)};
        if (e.nbJustified)
            absences += QString(" (+%1 J)").arg(e.nbJustified);
        QStringList values = {e.inscri, e.lastName, e.firstName, absences,QString::number(model->absencePercentage(e.nbAbsences),'f',2)+" %"};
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


    m_painter.end();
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
        qWarning() << "Impossible d'écrire le fichier :" << filePath;
        return;
    }
    QTextStream out(&file);
    // Point-virgule et BOM UTF-8 : ouverture directe dans Excel en français
    out.setGenerateByteOrderMark(true);
    const am::Info_t info {model->getCurrentInfo()};
    out << "Section;" << champ(info.section) << "\n"
        << "Module;" << champ(info.module) << " (" << model->getCourseTypeList() << ")\n"
        << "Séances effectuées;" << model->nbSessions() << ";Séances planifiées;" << model->nbTotalSessions()
        << ";Séances passées non pointées;" << model->nbUnmarkedSessions() << "\n\n";
    out << "N° Inscription;Nom;Prénom;E-mail;Absences;Absences justifiées;% des absences\n";
    for (const auto &e : model->getStudentList()) {
        out << champ(e.inscri) << ';' << champ(e.lastName) << ';' << champ(e.firstName) << ';'
            << champ(e.mail) << ';' << e.nbAbsences << ';' << e.nbJustified << ';'
            << QLocale(QLocale::French).toString(model->absencePercentage(e.nbAbsences), 'f', 2) << "\n";
    }
    out.flush();
    if (!file.commit()) {
        qWarning() << "Erreur d'écriture du fichier :" << filePath;
    }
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

    if (!m_painter.begin(&m_printer)) {
        qDebug() << "Erreur lors de l'ouverture de l'imprimante";
        return false;
    }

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

    return m_painter.end();
}
