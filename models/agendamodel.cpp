#include "agendamodel.h"
#include "datastore.h"
#include "misc.h"
#include "preferences.h"
#include <QDateTime>
#include <QSet>
#include <algorithm>

namespace {
    constexpr auto c_iso {"yyyy-MM-dd"};
    // Un dépassement de seuil est récent s'il n'existait pas ce nombre de jours plus tôt
    constexpr int c_recentDays {7};
}

AgendaModel::AgendaModel(QObject *parent)
    : QObject{parent}
{}

QVariantMap AgendaModel::toMap(const Session &s) {
    const QTime start {QTime::fromString(s.start, "hh:mm")};
    const bool started {QDateTime(QDate::fromString(s.date, c_iso), start) <= QDateTime::currentDateTime()};
    return {
        {"id", s.id}, {"section", s.section}, {"module", s.module}, {"type", s.type}, {"date", s.date},
        {"start", s.start}, {"end", am::calculateEndTime(s.start, s.duration.toInt())},
        {"begin", start.msecsSinceStartOfDay() / 60000}, {"duration", s.duration.toInt()},
        {"state", s.marked ? "marked" : (started ? "missing" : "planned")},
        {"sectionId", s.sectionId}, {"semestre", s.semestre}, {"moduleId", s.moduleId}
    };
}

QVariantList AgendaModel::sessions(const QString &from, const QString &to, int sectionId) const {
    SessionFilter filter;
    filter.from = QDate::fromString(from, c_iso);
    filter.to = QDate::fromString(to, c_iso);
    filter.sectionId = sectionId;
    QVariantList list;
    for (const Session &s : dal::dataStore().sessions().find(filter))
        list << toMap(s);
    return list;
}

QVariantMap AgendaModel::daysOff(const QString &from, const QString &to) const {
    const QDate first {QDate::fromString(from, c_iso)};
    const QDate last {QDate::fromString(to, c_iso)};
    QVariantMap days;
    if (!first.isValid() || !last.isValid())
        return days;
    for (const am::DayOff &d : Preferences::instance().daysOff(first, last)) {
        for (QDate day {std::max(first, d.from)}; day <= std::min(last, d.to); day = day.addDays(1)) {
            const QString key {day.toString(c_iso)};
            // Les jours fériés viennent en premier : ils priment sur les vacances
            if (!days.contains(key))
                days[key] = d.label.isEmpty() ? QString("Vacances") : d.label;
        }
    }
    return days;
}

QVariantList AgendaModel::missingSessions() const {
    SessionFilter filter;
    filter.to = QDate::currentDate();
    QVariantList list;
    for (const Session &s : dal::dataStore().sessions().find(filter)) {
        if (s.marked)
            continue;
        const QVariantMap map {toMap(s)};
        // Séance d'aujourd'hui pas encore commencée
        if (map["state"].toString() == "missing")
            list << map;
    }
    return list;
}

QVariantList AgendaModel::criticalStudents() const {
    const Preferences &preferences {Preferences::instance()};
    auto &statistics {dal::dataStore().statistics()};
    const QDate today {QDate::currentDate()};
    auto critical = [&](const QDate &until) {
        auto rows {statistics.byStudentAndModule(until)};
        rows.removeIf([&](const StudentModuleTally &r) {
            return preferences.absenceRate(r.tally) <= preferences.criticalThreshold();
        });
        return rows;
    };
    const auto rows {critical(today)};
    if (rows.isEmpty())
        return {};
    QSet<QPair<int, int>> before;
    for (const StudentModuleTally &r : critical(today.addDays(-c_recentDays)))
        before.insert({r.studentId, r.moduleId});

    QVariantList list;
    for (const StudentModuleTally &r : rows) {
        list << QVariantMap{{"studentId", r.studentId}, {"semestre", r.semestre}, {"student", r.student}, {"section", r.section}, {"module", r.module},
                            {"rate", preferences.absenceRate(r.tally)},
                            {"recent", !before.contains({r.studentId, r.moduleId})}};
    }
    std::stable_sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap x {a.toMap()}, y {b.toMap()};
        if (x["recent"].toBool() != y["recent"].toBool())
            return x["recent"].toBool();
        return x["rate"].toDouble() > y["rate"].toDouble();
    });
    return list;
}
