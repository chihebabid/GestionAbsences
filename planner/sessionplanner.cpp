#include "sessionplanner.h"
#include "datastore.h"
#include "misc.h"
#include "preferences.h"
#include <QDate>
#include <QDebug>
#include <QTime>
#include <algorithm>

namespace {
    constexpr auto c_display {"dd/MM/yyyy"};
    constexpr auto c_iso {"yyyy-MM-dd"};

    int minutes(const QString &time) {
        return QTime::fromString(time, "hh:mm").msecsSinceStartOfDay() / 60000;
    }
}

SessionPlanner::SessionPlanner(QObject *parent)
    : QObject{parent}
{}

QList<QDate> SessionPlanner::occurrences(const QString& date, const int weeks, const bool skipDaysOff) {
    QList<QDate> dates;
    const QDate firstDate {QDate::fromString(date, c_display)};
    if (!firstDate.isValid())
        return dates;
    for (int week {}; week < weeks; ++week) {
        const QDate day {firstDate.addDays(7 * week)};
        if (!skipDaysOff || Preferences::instance().dayOffLabel(day).isEmpty())
            dates << day;
    }
    return dates;
}

QStringList SessionPlanner::describeDaysOff(const QList<QDate>& dates) {
    QStringList result;
    for (const QDate &day : dates) {
        const QString label {Preferences::instance().dayOffLabel(day)};
        if (!label.isEmpty())
            result << day.toString(c_display) + " : " + label;
    }
    return result;
}

QStringList SessionPlanner::conflictsOn(const int sectionId, const QList<QDate>& dates, const QString& startTime,
                                        const int duration, const QSet<int>& excludedIds) {
    QStringList conflicts;
    if (dates.isEmpty() || sectionId < 0 || !QTime::fromString(startTime, "hh:mm").isValid())
        return conflicts;
    const int begin {minutes(startTime)};
    const int end {begin + duration};

    // Séances de la section sur la période (tous modules : une section n'a qu'un cours à la fois)
    SessionFilter filter;
    filter.from = *std::min_element(dates.cbegin(), dates.cend());
    filter.to = *std::max_element(dates.cbegin(), dates.cend());
    filter.sectionId = sectionId;
    const auto sessions {dal::dataStore().sessions().find(filter)};
    for (const Session &s : sessions) {
        const QDate day {QDate::fromString(s.date, c_iso)};
        if (excludedIds.contains(s.id) || !dates.contains(day))
            continue;
        const int sBegin {minutes(s.start)};
        const int sEnd {sBegin + s.duration.toInt()};
        // Créneaux qui se recouvrent (se suivre sans se recouvrir est permis)
        if (sBegin < end && begin < sEnd) {
            conflicts << QString("%1  %2 - %3  %4 (%5)")
                             .arg(day.toString(c_display), s.start,
                                  am::calculateEndTime(s.start, s.duration.toInt()), s.module, s.type);
        }
    }
    return conflicts;
}

QStringList SessionPlanner::findConflicts(const int moduleId, const QString& date, const QString& startTime,
                                          const int duration, const int weeks, const int excludeSessionId,
                                          const bool skipDaysOff) {
    return conflictsOn(dal::dataStore().modules().findSectionId(moduleId),
                       occurrences(date, std::max(weeks, 1), skipDaysOff), startTime, duration, {excludeSessionId});
}

QStringList SessionPlanner::findDaysOff(const QString& date, const int weeks) const {
    return describeDaysOff(occurrences(date, std::max(weeks, 1), false));
}

int SessionPlanner::addSession(const int moduleId, const int courseType, const QString& date, const QString& startTime,
                               const int duration, const int weeks, const bool skipDaysOff) {
    auto &store {dal::dataStore()};
    // Dates retenues (format dd/MM/yyyy)
    const QList<QDate> dates {occurrences(date, weeks, skipDaysOff)};
    if (dates.isEmpty()) {
        qWarning() << "Date ou nombre de semaines invalide, ou aucun jour ouvré :" << date << weeks;
        return -1;
    }
    int firstId {-1};

    // Toutes les séances et leurs absences sont créées ensemble, ou pas du tout
    const bool ok {store.transaction([&]() {
        const int serieId {dates.size() > 1 ? store.sessions().nextSerieId() : -1};
        if (dates.size() > 1 && serieId < 0)
            return false;
        for (const QDate &day : dates) {
            const int sessionId {store.sessions().insert(moduleId, courseType, day, startTime, duration, serieId)};
            if (sessionId < 0) {
                qWarning()<<"module_id: "<<moduleId<<" type_id:"<<courseType<<" date: "<<day<<" duree: "<<duration;
                return false;
            }
            if (firstId < 0)
                firstId = sessionId;
            // Une absence (non marquée) pour chaque étudiant de la section
            if (store.absences().insertMissing(sessionId) < 0)
                return false;
        }
        return true;
    })};
    return ok ? firstId : -1;
}

QList<Session> SessionPlanner::series(const int sessionId, const bool followingOnly) {
    auto &repository {dal::dataStore().sessions()};
    SessionFilter one;
    one.sessionId = sessionId;
    const auto found {sessionId < 0 ? QList<Session>{} : repository.find(one)};
    if (found.isEmpty() || found.first().serieId < 0)
        return {};
    const Session &current {found.first()};
    SessionFilter filter;
    filter.serieId = current.serieId;
    QList<Session> sessions {repository.find(filter)};
    if (followingOnly) {
        sessions.removeIf([&current](const Session &s) {
            return s.date < current.date || (s.date == current.date && s.start < current.start);
        });
    }
    return sessions;
}

QVariantMap SessionPlanner::seriesInfo(const int sessionId) const {
    auto marked = [](const QList<Session> &sessions) {
        return static_cast<int>(std::count_if(sessions.cbegin(), sessions.cend(), [](const Session &s) { return s.marked; }));
    };
    const auto all {series(sessionId, false)};
    // Dernière séance restante d'une série : traitée comme une séance isolée
    if (all.size() < 2)
        return {{"total", 0}, {"totalMarked", 0}, {"following", 0}, {"followingMarked", 0}};
    const auto following {series(sessionId, true)};
    return {{"total", all.size()}, {"totalMarked", marked(all)},
            {"following", following.size()}, {"followingMarked", marked(following)}};
}

int SessionPlanner::removeSeries(const int sessionId, const bool followingOnly) {
    auto &store {dal::dataStore()};
    const auto sessions {series(sessionId, followingOnly)};
    const bool ok {!sessions.isEmpty() && store.transaction([&]() {
        return std::all_of(sessions.cbegin(), sessions.cend(), [&store](const Session &s) {
            return store.sessions().remove(s.id);
        });
    })};
    return ok ? sessions.size() : -1;
}

QList<QDate> SessionPlanner::shiftedDates(const QList<Session>& sessions, const int sessionId, const QString& date) {
    const QDate target {QDate::fromString(date, c_display)};
    const auto current {std::find_if(sessions.cbegin(), sessions.cend(), [sessionId](const Session &s) { return s.id == sessionId; })};
    if (!target.isValid() || current == sessions.cend())
        return {};
    const qint64 shift {QDate::fromString(current->date, c_iso).daysTo(target)};
    QList<QDate> dates;
    for (const Session &s : sessions)
        dates << QDate::fromString(s.date, c_iso).addDays(shift);
    return dates;
}

bool SessionPlanner::rescheduleSeries(const int sessionId, const QString& date, const QString& startTime,
                                      const int duration, const bool followingOnly) {
    auto &store {dal::dataStore()};
    const auto sessions {series(sessionId, followingOnly)};
    const auto dates {shiftedDates(sessions, sessionId, date)};
    return !dates.isEmpty() && store.transaction([&]() {
        for (qsizetype i {}; i < sessions.size(); ++i) {
            if (!store.sessions().reschedule(sessions[i].id, dates[i], startTime, duration))
                return false;
        }
        return true;
    });
}

QStringList SessionPlanner::findSeriesConflicts(const int sessionId, const QString& date, const QString& startTime,
                                                const int duration, const bool followingOnly) const {
    const auto sessions {series(sessionId, followingOnly)};
    if (sessions.isEmpty())
        return {};
    // Les séances décalées ne se gênent pas entre elles
    QSet<int> ids;
    for (const Session &s : sessions)
        ids << s.id;
    return conflictsOn(sessions.first().sectionId, shiftedDates(sessions, sessionId, date), startTime, duration, ids);
}

QStringList SessionPlanner::findSeriesDaysOff(const int sessionId, const QString& date, const bool followingOnly) const {
    return describeDaysOff(shiftedDates(series(sessionId, followingOnly), sessionId, date));
}
