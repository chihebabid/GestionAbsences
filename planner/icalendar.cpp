#include "icalendar.h"
#include <QDateTime>
#include <QHash>
#include <QRegularExpression>
#include <QTimeZone>
#include <algorithm>

namespace {
    // Caractères réservés dans les textes
    QString escaped(QString text) {
        return text.replace('\\', "\\\\").replace(';', "\\;").replace(',', "\\,")
                   .remove('\r').replace('\n', "\\n");
    }

    // Ajoute une ligne, coupée à 75 octets sans couper un caractère UTF-8
    void addLine(QByteArray &out, const QString &line) {
        const QByteArray bytes {line.toUtf8()};
        int length {};
        for (int i {}; i < bytes.size(); ++i) {
            const bool startsCharacter {(bytes[i] & 0xC0) != 0x80};
            // Un caractère UTF-8 occupe au plus 4 octets
            if (startsCharacter && length > 71) {
                out += "\r\n ";
                length = 1;
            }
            out += bytes[i];
            ++length;
        }
        out += "\r\n";
    }

    // Texte sans les échappements de escaped()
    QString unescaped(const QString &text) {
        QString result;
        for (int i {}; i < text.size(); ++i) {
            if (text[i] == '\\' && i + 1 < text.size()) {
                ++i;
                result += text[i] == 'n' || text[i] == 'N' ? QChar(' ') : text[i];
            } else {
                result += text[i];
            }
        }
        return result.simplified();
    }

    // Propriété "NOM;PARAMÈTRES:valeur" ; un paramètre entre guillemets peut contenir « : »
    QPair<QString, QString> splitProperty(const QString &line) {
        bool quoted {false};
        for (int i {}; i < line.size(); ++i) {
            if (line[i] == '"')
                quoted = !quoted;
            else if (line[i] == ':' && !quoted)
                return {line.left(i).section(';', 0, 0).trimmed().toUpper(), line.mid(i + 1).trimmed()};
        }
        return {};
    }

    QDate toDate(const QString &value) {
        return QDate::fromString(value.left(8), "yyyyMMdd");
    }

    // Journée entière : date seule, ou minuit (certains logiciels)
    bool isWholeDay(const QString &value) {
        return value.size() == 8 || (value.size() == 15 && value.endsWith("T000000"));
    }

    // Répétition annuelle à date fixe : intervalle en années, 0 si la règle n'est pas gérée
    int yearlyInterval(const QHash<QString, QString> &rule, const QDate &start) {
        for (auto it {rule.cbegin()}; it != rule.cend(); ++it) {
            const bool known {(it.key() == "FREQ" && it.value() == "YEARLY")
                              || it.key() == "INTERVAL" || it.key() == "COUNT" || it.key() == "UNTIL" || it.key() == "WKST"
                              || (it.key() == "BYMONTH" && it.value().toInt() == start.month())
                              || (it.key() == "BYMONTHDAY" && it.value().toInt() == start.day())};
            if (!known)
                return 0;
        }
        return rule.contains("FREQ") ? std::max(1, rule.value("INTERVAL", "1").toInt()) : 0;
    }

    // Ajoute au résultat les jours d'un événement
    void addEvent(am::CalendarImport &result, const QHash<QString, QString> &event, const QDate &from, const QDate &to) {
        const QString start {event.value("DTSTART")};
        const QString end {event.value("DTEND")};
        const QDate first {toDate(start)};
        if (!first.isValid() || event.value("STATUS").toUpper() == "CANCELLED")
            return;
        if (!isWholeDay(start) || (!end.isEmpty() && !isWholeDay(end)) || (start.size() > 8 && end.isEmpty())) {
            ++result.timed;
            return;
        }
        // La fin est exclue ; sans fin ni durée, l'événement dure un jour
        qint64 length {end.isEmpty() ? 1 : first.daysTo(toDate(end))};
        static const QRegularExpression duration("^\\+?P(\\d+)([DW])$");
        const auto match {duration.match(event.value("DURATION"))};
        if (end.isEmpty() && match.hasMatch())
            length = match.captured(1).toInt() * (match.captured(2) == "W" ? 7 : 1);
        length = std::max<qint64>(1, length);

        QList<QDate> starts {first};
        if (event.contains("RRULE")) {
            QHash<QString, QString> rule;
            for (const QString &part : event.value("RRULE").toUpper().split(';', Qt::SkipEmptyParts))
                rule[part.section('=', 0, 0)] = part.section('=', 1);
            const int interval {yearlyInterval(rule, first)};
            const int count {rule.value("COUNT", "0").toInt()};
            const QDate until {toDate(rule.value("UNTIL"))};
            if (!interval)
                ++result.partial;
            for (int i {1}; interval && (!count || i < count); ++i) {
                const QDate next {first.addYears(i * interval)};
                if (!next.isValid() || next > to || (until.isValid() && next > until))
                    break;
                // 29 février : seulement les années bissextiles
                if (next.day() == first.day())
                    starts << next;
            }
        }
        const QStringList excluded {event.value("EXDATE").split(',', Qt::SkipEmptyParts)};
        const QString description {event.value("DESCRIPTION").toLower()};
        bool found {false};
        for (const QDate &day : starts) {
            const QDate last {day.addDays(length - 1)};
            if (day > to || last < from)
                continue;
            found = true;
            const bool removed {std::any_of(excluded.begin(), excluded.end(), [&](const QString &e) { return toDate(e) == day; })};
            const bool known {std::any_of(result.days.begin(), result.days.end(), [&](const am::CalendarDay &d) {
                return d.day.from == day && d.day.to == last;
            })};
            if (!removed && !known)
                // Google classe les jours en « Jour férié » et « Célébration » (Observance)
                result.days << am::CalendarDay{{day, last, unescaped(event.value("SUMMARY"))},
                                               description.startsWith("observance") || description.startsWith("célébration")};
        }
        if (!found)
            ++result.outside;
    }
}

QByteArray am::toICalendar(const QList<Session> &sessions, int startYear) {
    const QDateTime now {QDateTime::currentDateTimeUtc()};
    const QString stamp {now.toString("yyyyMMdd'T'HHmmss'Z'")};
    // Croissant d'un export à l'autre (secondes) : un agenda qui connaît déjà la séance la met à
    // jour. Jamais négatif, même si l'horloge de l'ordinateur est en retard
    const qint64 sequence {std::max<qint64>(0, QDateTime(QDate(2026, 1, 1), QTime(0, 0), QTimeZone::UTC).secsTo(now))};

    QByteArray out;
    addLine(out, "BEGIN:VCALENDAR");
    addLine(out, "VERSION:2.0");
    addLine(out, "PRODID:-//EnhanceTech//GestionAbsences//FR");
    addLine(out, "CALSCALE:GREGORIAN");
    addLine(out, QString("X-WR-CALNAME:Séances %1-%2").arg(startYear).arg(startYear + 1));
    addLine(out, "X-WR-TIMEZONE:" + QString::fromLatin1(QTimeZone::systemTimeZoneId()));
    for (const Session &s : sessions) {
        const QDate date {QDate::fromString(s.date, "yyyy-MM-dd")};
        const QTime time {QTime::fromString(s.start, "hh:mm")};
        if (!date.isValid() || !time.isValid())
            continue;
        // Horaires de l'ordinateur, écrits en UTC : chaque agenda les affiche dans son fuseau
        const QDateTime start {QDateTime(date, time, QTimeZone::systemTimeZone()).toUTC()};
        const QDateTime end {start.addSecs(s.duration.toInt() * 60)};
        addLine(out, "BEGIN:VEVENT");
        addLine(out, QString("UID:seance-%1-%2@gestionabsences").arg(startYear).arg(s.id));
        addLine(out, "DTSTAMP:" + stamp);
        addLine(out, QString("SEQUENCE:%1").arg(sequence));
        addLine(out, "DTSTART:" + start.toString("yyyyMMdd'T'HHmmss'Z'"));
        addLine(out, "DTEND:" + end.toString("yyyyMMdd'T'HHmmss'Z'"));
        addLine(out, "SUMMARY:" + escaped(QString("%1 (%2) - %3").arg(s.module, s.type, s.section)));
        addLine(out, "END:VEVENT");
    }
    addLine(out, "END:VCALENDAR");
    return out;
}

am::CalendarImport am::readICalendar(const QByteArray &data, const QDate &from, const QDate &to) {
    CalendarImport result;
    QString text {QString::fromUtf8(data)};
    if (text.startsWith(QChar(0xFEFF)))
        text.remove(0, 1);
    text.replace("\r\n", "\n").replace('\r', '\n');
    // Lignes coupées : la suite commence par une espace ou une tabulation
    text.remove("\n ").remove("\n\t");

    // Blocs imbriqués : les propriétés d'un rappel (VALARM) ne sont pas celles de l'événement
    QStringList blocks;
    QHash<QString, QString> event;
    for (const QString &line : text.split('\n', Qt::SkipEmptyParts)) {
        const auto [name, value] {splitProperty(line)};
        if (name == "BEGIN") {
            blocks << value.toUpper();
            if (blocks.size() == 1 && blocks.constFirst() == "VCALENDAR")
                result.valid = true;
            if (blocks.constLast() == "VEVENT")
                event.clear();
        } else if (name == "END") {
            if (!blocks.isEmpty() && blocks.takeLast() == "VEVENT")
                addEvent(result, event, from, to);
        } else if (!blocks.isEmpty() && blocks.constLast() == "VEVENT") {
            // EXDATE peut être répété
            event[name] = name == "EXDATE" && event.contains(name) ? event[name] + "," + value : value;
        }
        if (!result.valid)
            return result;
    }
    std::stable_sort(result.days.begin(), result.days.end(), [](const CalendarDay &a, const CalendarDay &b) {
        return a.day.from < b.day.from;
    });
    return result;
}
