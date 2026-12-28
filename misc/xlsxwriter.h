#ifndef XLSXWRITER_H
#define XLSXWRITER_H
#include <QByteArray>
#include <QList>
#include <QString>
#include <QVariant>

/*
 * Classeur Excel (.xlsx) minimal : plusieurs feuilles de textes et de nombres.
 */
namespace am {
    enum class CellStyle { Normal = 0, Header = 1, Decimal = 2 };

    struct Cell {
        QVariant value;     // Un nombre reste un nombre dans Excel, le reste est écrit en texte
        CellStyle style {CellStyle::Normal};
    };

    struct Sheet {
        QString name;       // Adapté aux règles d'Excel et rendu unique à l'écriture
        QList<QList<Cell>> rows;
        QList<double> columnWidths;     // En caractères
    };

    QByteArray writeXlsx(const QList<Sheet> &sheets);
}

#endif // XLSXWRITER_H
