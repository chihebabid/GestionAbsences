#include "preferences.h"
#include "icalendar.h"
#include <QFile>
#include <QSettings>
#include <algorithm>

namespace {
    constexpr auto c_display {"dd/MM/yyyy"};
    constexpr auto c_iso {"yyyy-MM-dd"};
    const QString c_defaultSubject {"Avertissement : absences en {module}"};
    const QString c_defaultBody {"Bonjour,\n\nVotre taux d'absences non justifiées dans le module {module} "
                                 "dépasse {seuil} %.\nNous vous rappelons que l'assiduité est obligatoire."
                                 "\n\nCordialement,"};

    QVariantList toVariants(const QList<am::DayOff> &periods) {
        QVariantList list;
        for (const am::DayOff &p : periods)
            list << QVariantMap{{"from", p.from.toString(c_display)}, {"to", p.to.toString(c_display)}, {"label", p.label}};
        return list;
    }

    QList<am::DayOff> fromVariants(const QVariantList &list) {
        QList<am::DayOff> periods;
        for (const QVariant &v : list) {
            const QVariantMap map {v.toMap()};
            const am::DayOff p {QDate::fromString(map["from"].toString(), c_display),
                                QDate::fromString(map["to"].toString(), c_display), map["label"].toString().trimmed()};
            if (p.from.isValid() && p.to.isValid() && p.from <= p.to)
                periods << p;
        }
        std::stable_sort(periods.begin(), periods.end(), [](const am::DayOff &a, const am::DayOff &b) { return a.from < b.from; });
        return periods;
    }
}

Preferences &Preferences::instance() {
    static Preferences preferences;
    return preferences;
}

Preferences::Preferences(QObject *parent) : QObject{parent} {
    load();
}

QVariantMap Preferences::defaults() const {
    const QString country {am::holidayCountries().constFirst()};
    return {
        {"warningThreshold", 15}, {"criticalThreshold", 30}, {"hourly", false}, {"latePerAbsence", 0},
        {"mailSubject", c_defaultSubject}, {"mailBody", c_defaultBody}, {"country", country}, {"theme", "light"},
        {"periods", toVariants(am::universityVacations(country))}
    };
}

void Preferences::load() {
    const QSettings settings;
    const QVariantMap base {defaults()};
    auto value = [&](const char *key) { return settings.value(QString("preferences/") + key, base.value(key)); };
    m_warning = std::clamp(value("warningThreshold").toInt(), 1, 99);
    m_critical = std::clamp(value("criticalThreshold").toInt(), m_warning + 1, 100);
    m_hourly = value("hourly").toBool();
    m_latePerAbsence = std::max(0, value("latePerAbsence").toInt());
    m_mailSubject = value("mailSubject").toString();
    m_mailBody = value("mailBody").toString();
    m_country = value("country").toString();
    m_theme = value("theme").toString();
    m_workedHolidays = value("workedHolidays").toStringList();
    m_periods = fromVariants(value("periods").toList());
}

void Preferences::save(const QVariantMap &values) {
    QSettings settings;
    for (const char *key : {"warningThreshold", "criticalThreshold", "hourly", "latePerAbsence",
                            "mailSubject", "mailBody", "country", "theme", "periods"}) {
        if (values.contains(key))
            settings.setValue(QString("preferences/") + key, values.value(key));
    }
    if (values.contains("holidays")) {
        // Seuls les jours modifiés changent : les autres sont conservés, sauf réinitialisation
        QStringList worked {values.value("resetHolidays").toBool() ? QStringList{} : m_workedHolidays};
        for (const QVariant &v : values.value("holidays").toList()) {
            const QVariantMap map {v.toMap()};
            const QString day {QDate::fromString(map["date"].toString(), c_display).toString(c_iso)};
            worked.removeAll(day);
            if (!map["excluded"].toBool())
                worked << day;
        }
        settings.setValue("preferences/workedHolidays", worked);
    }
    settings.sync();
    load();
    emit changed();
}

QStringList Preferences::countries() const {
    return am::holidayCountries();
}

QString Preferences::rateDefinition() const {
    QString text {m_hourly ? "Taux d'absence = heures d'absence non justifiée / heures de présences saisies"
                           : "Taux d'absence = absences non justifiées / présences saisies"};
    if (m_latePerAbsence == 1)
        text += " ; un retard compte comme une absence";
    else if (m_latePerAbsence > 1)
        text += QString(" ; %1 retards comptent pour une absence").arg(m_latePerAbsence);
    return text;
}

double Preferences::absenceRate(const PresenceTally &t) const {
    const double total = m_hourly ? t.markedMinutes : t.marked();
    if (total <= 0)
        return 0.0;
    double absences = m_hourly ? t.absentMinutes : t.absent;
    if (m_latePerAbsence > 0)
        absences += static_cast<double>(m_hourly ? t.lateMinutes : t.late) / m_latePerAbsence;
    return 100.0 * absences / total;
}

QList<am::DayOff> Preferences::daysOff(const QDate &from, const QDate &to) const {
    QList<am::DayOff> days;
    for (const am::DayOff &d : am::publicHolidays(m_country, from, to)) {
        if (!m_workedHolidays.contains(d.from.toString(c_iso)))
            days << d;
    }
    for (const am::DayOff &p : m_periods) {
        if (p.from <= to && p.to >= from)
            days << p;
    }
    return days;
}

QString Preferences::dayOffLabel(const QDate &date) const {
    if (!date.isValid())
        return {};
    const auto days {daysOff(date, date)};
    if (days.isEmpty())
        return {};
    return days.first().label.isEmpty() ? QString("Vacances") : days.first().label;
}

QVariantList Preferences::holidays(const QString &country, int startYear) const {
    QVariantList list;
    for (const am::DayOff &d : am::publicHolidays(country, QDate(startYear, 9, 1), QDate(startYear + 1, 8, 31))) {
        list << QVariantMap{{"date", d.from.toString(c_display)}, {"label", d.label}, {"approximate", d.approximate},
                            {"excluded", !m_workedHolidays.contains(d.from.toString(c_iso))}};
    }
    return list;
}

QVariantList Preferences::periods() const {
    return toVariants(m_periods);
}

QString Preferences::checkPeriod(const QString &from, const QString &to) const {
    const QDate first {QDate::fromString(from, c_display)};
    const QDate last {QDate::fromString(to, c_display)};
    if (!first.isValid() || !last.isValid())
        return "Dates attendues au format jj/mm/aaaa.";
    if (last < first)
        return "La fin de la période précède son début.";
    return {};
}

QVariantMap Preferences::readCalendar(const QUrl &file, int startYear) const {
    // Un calendrier de jours fériés est petit : ne pas charger un fichier choisi par erreur
    constexpr qint64 maxSize {10 * 1024 * 1024};
    QFile source(file.toLocalFile());
    if (!source.open(QIODevice::ReadOnly) || source.size() > maxSize)
        return {{"error", "Impossible de lire ce fichier."}};
    const am::CalendarImport calendar {am::readICalendar(source.readAll(), QDate(startYear, 9, 1), QDate(startYear + 1, 8, 31))};
    if (!calendar.valid)
        return {{"error", "Ce fichier n'est pas un calendrier iCalendar (.ics)."}};
    QVariantList days;
    for (const am::CalendarDay &d : calendar.days) {
        days << QVariantMap{{"from", d.day.from.toString(c_display)}, {"to", d.day.to.toString(c_display)},
                            {"label", d.day.label}, {"observance", d.observance}};
    }
    return {{"error", ""}, {"days", days}, {"timed", calendar.timed}, {"outside", calendar.outside}, {"partial", calendar.partial}};
}
