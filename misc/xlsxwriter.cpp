#include "xlsxwriter.h"
#include <QRegularExpression>
#include <QSet>
#include <QtEndian>
#include <array>

namespace {
    const QString c_xml {"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"};
    const QString c_main {"http://schemas.openxmlformats.org/spreadsheetml/2006/main"};
    const QString c_rel {"http://schemas.openxmlformats.org/officeDocument/2006/relationships"};
    const QString c_package {"http://schemas.openxmlformats.org/package/2006/"};

    quint32 crc32(const QByteArray &data) {
        static const auto table {[]() {
            std::array<quint32, 256> t {};
            for (quint32 i {}; i < 256; ++i) {
                quint32 c {i};
                for (int k {}; k < 8; ++k)
                    c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
                t[i] = c;
            }
            return t;
        }()};
        quint32 crc {0xFFFFFFFFu};
        for (const char c : data)
            crc = table[(crc ^ static_cast<uchar>(c)) & 0xFF] ^ (crc >> 8);
        return crc ^ 0xFFFFFFFFu;
    }

    template<typename T>
    void put(QByteArray &out, T value) {
        value = qToLittleEndian(value);
        out.append(reinterpret_cast<const char *>(&value), sizeof value);
    }

    // Archive ZIP sans compression (un .xlsx est une archive de fichiers XML)
    class ZipWriter {
    public:
        void add(const QByteArray &name, const QString &text) {
            const QByteArray data {text.toUtf8()};
            QByteArray header;
            put<quint16>(header, 20);           // Version requise
            put<quint16>(header, 0x0800);       // Noms en UTF-8
            put<quint16>(header, 0);            // Sans compression
            put<quint16>(header, 0);            // Heure
            put<quint16>(header, 0x0021);       // Date : 01/01/1980
            put<quint32>(header, crc32(data));
            put<quint32>(header, data.size());
            put<quint32>(header, data.size());
            put<quint16>(header, name.size());
            put<quint16>(header, 0);            // Champ supplémentaire
            put<quint32>(m_directory, 0x02014b50);
            put<quint16>(m_directory, 20);
            m_directory += header;
            put<quint16>(m_directory, 0);       // Commentaire
            put<quint16>(m_directory, 0);       // Disque
            put<quint16>(m_directory, 0);       // Attributs
            put<quint32>(m_directory, 0);
            put<quint32>(m_directory, m_files.size());
            m_directory += name;
            put<quint32>(m_files, 0x04034b50);
            m_files += header + name + data;
            ++m_count;
        }

        QByteArray finish() const {
            QByteArray out {m_files + m_directory};
            put<quint32>(out, 0x06054b50);
            put<quint16>(out, 0);
            put<quint16>(out, 0);
            put<quint16>(out, m_count);
            put<quint16>(out, m_count);
            put<quint32>(out, m_directory.size());
            put<quint32>(out, m_files.size());
            put<quint16>(out, 0);
            return out;
        }
    private:
        QByteArray m_files;
        QByteArray m_directory;
        int m_count {};
    };

    QString escaped(QString text) {
        // Caractères de contrôle interdits en XML
        static const QRegularExpression control {"[\\x00-\\x08\\x0B\\x0C\\x0E-\\x1F\\x{FFFE}\\x{FFFF}]"};
        return text.remove(control).toHtmlEscaped();
    }

    // Règles d'Excel : 31 caractères au plus, sans []:*?/\ ni apostrophe aux extrémités, sans doublon
    QString sheetName(const QString &wanted, QSet<QString> &used) {
        static const QRegularExpression forbidden {"[\\[\\]:*?/\\\\\\x00-\\x1F]"};
        QString base {QString(wanted).replace(forbidden, " ").simplified()};
        while (base.startsWith('\''))
            base.remove(0, 1);
        base = base.left(31);
        while (base.endsWith('\'') || base.endsWith(' '))
            base.chop(1);
        if (base.isEmpty() || base.compare("History", Qt::CaseInsensitive) == 0)
            base = "Feuille";
        QString name {base};
        for (int n {2}; used.contains(name.toLower()); ++n) {
            const QString suffix {QString(" (%1)").arg(n)};
            name = base.left(31 - suffix.size()) + suffix;
        }
        used.insert(name.toLower());
        return name;
    }

    QString columnName(int index) {
        QString name;
        for (++index; index > 0; index = (index - 1) / 26)
            name.prepend(QChar('A' + (index - 1) % 26));
        return name;
    }

    QString sheetXml(const am::Sheet &sheet) {
        QString xml {c_xml + "<worksheet xmlns=\"" + c_main + "\">"};
        if (!sheet.columnWidths.isEmpty()) {
            xml += "<cols>";
            for (int c {}; c < sheet.columnWidths.size(); ++c)
                xml += QString("<col min=\"%1\" max=\"%1\" width=\"%2\" customWidth=\"1\"/>").arg(c + 1).arg(sheet.columnWidths[c]);
            xml += "</cols>";
        }
        xml += "<sheetData>";
        for (int r {}; r < sheet.rows.size(); ++r) {
            xml += QString("<row r=\"%1\">").arg(r + 1);
            for (int c {}; c < sheet.rows[r].size(); ++c) {
                const am::Cell &cell {sheet.rows[r][c]};
                if (!cell.value.isValid())
                    continue;
                xml += "<c r=\"" + columnName(c) + QString::number(r + 1) + "\" s=\"" + QString::number(static_cast<int>(cell.style)) + "\"";
                const int type {cell.value.typeId()};
                if (type == QMetaType::Int || type == QMetaType::Double)
                    xml += "><v>" + QString::number(cell.value.toDouble(), 'g', 15) + "</v></c>";
                else
                    xml += " t=\"inlineStr\"><is><t xml:space=\"preserve\">" + escaped(cell.value.toString()) + "</t></is></c>";
            }
            xml += "</row>";
        }
        return xml + "</sheetData></worksheet>";
    }
}

QByteArray am::writeXlsx(const QList<Sheet> &sheets) {
    ZipWriter zip;
    QString types;
    QString list;
    QString relations;
    QSet<QString> names;
    for (int i {1}; i <= sheets.size(); ++i) {
        types += QString("<Override PartName=\"/xl/worksheets/sheet%1.xml\" "
                         "ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>").arg(i);
        list += "<sheet name=\"" + escaped(sheetName(sheets[i - 1].name, names)) + QString("\" sheetId=\"%1\" r:id=\"rId%1\"/>").arg(i);
        relations += QString("<Relationship Id=\"rId%1\" Type=\"").arg(i) + c_rel + QString("/worksheet\" Target=\"worksheets/sheet%1.xml\"/>").arg(i);
    }
    relations += QString("<Relationship Id=\"rId%1\" Type=\"").arg(sheets.size() + 1) + c_rel + "/styles\" Target=\"styles.xml\"/>";

    zip.add("[Content_Types].xml", c_xml + "<Types xmlns=\"" + c_package + "content-types\">"
            "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
            "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
            "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
            "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>"
            + types + "</Types>");
    zip.add("_rels/.rels", c_xml + "<Relationships xmlns=\"" + c_package + "relationships\"><Relationship Id=\"rId1\" Type=\""
            + c_rel + "/officeDocument\" Target=\"xl/workbook.xml\"/></Relationships>");
    zip.add("xl/workbook.xml", c_xml + "<workbook xmlns=\"" + c_main + "\" xmlns:r=\"" + c_rel + "\"><sheets>" + list + "</sheets></workbook>");
    zip.add("xl/_rels/workbook.xml.rels", c_xml + "<Relationships xmlns=\"" + c_package + "relationships\">" + relations + "</Relationships>");
    // Styles, dans l'ordre de CellStyle : normal, en-tête (gras sur fond bleu), nombre à deux décimales
    zip.add("xl/styles.xml", c_xml + "<styleSheet xmlns=\"" + c_main + "\">"
            "<fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font>"
            "<font><b/><sz val=\"11\"/><color rgb=\"FFFFFFFF\"/><name val=\"Calibri\"/></font></fonts>"
            "<fills count=\"3\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"
            "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF0078D4\"/></patternFill></fill></fills>"
            "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
            "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
            "<cellXfs count=\"3\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
            "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"0\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\"/>"
            "<xf numFmtId=\"2\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyNumberFormat=\"1\"/></cellXfs></styleSheet>");
    for (int i {1}; i <= sheets.size(); ++i)
        zip.add("xl/worksheets/sheet" + QByteArray::number(i) + ".xml", sheetXml(sheets[i - 1]));
    return zip.finish();
}
