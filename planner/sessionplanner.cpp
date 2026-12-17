#include "sessionplanner.h"
#include "datastore.h"
#include "misc.h"
#include <QDate>
#include <QDebug>
#include <QTime>
SessionPlanner::SessionPlanner(QObject *parent)
    : QObject{parent}
{}


QStringList SessionPlanner::findConflicts(const int moduleId, const QString& date, const QString& startTime,
                                          const int duration, const int weeks, const int excludeSessionId) {
    QStringList conflicts;
    auto &store {dal::dataStore()};
    const QDate firstDate {QDate::fromString(date, "dd/MM/yyyy")};
    const QTime start {QTime::fromString(startTime, "hh:mm")};
    const int sectionId {store.modules().findSectionId(moduleId)};
    if (!firstDate.isValid() || !start.isValid() || sectionId < 0)
        return conflicts;
    const int begin {start.msecsSinceStartOfDay() / 60000};
    const int end {begin + duration};

    // Séances de la section à partir du premier jour (tous modules : une section n'a qu'un cours à la fois)
    SessionFilter filter;
    filter.from = firstDate;
    filter.sectionId = sectionId;
    const auto sessions {store.sessions().find(filter)};
    for (int week {}; week < std::max(weeks, 1); ++week) {
        const QString day {firstDate.addDays(7 * week).toString("yyyy-MM-dd")};
        for (const Session &s : sessions) {
            if (s.id == excludeSessionId || s.date != day)
                continue;
            const int sBegin {QTime::fromString(s.start, "hh:mm").msecsSinceStartOfDay() / 60000};
            const int sEnd {sBegin + s.duration.toInt()};
            // Créneaux qui se recouvrent (se suivre sans se recouvrir est permis)
            if (sBegin < end && begin < sEnd) {
                conflicts << QString("%1  %2 - %3  %4 (%5)")
                                 .arg(QDate::fromString(s.date, "yyyy-MM-dd").toString("dd/MM/yyyy"), s.start,
                                      am::calculateEndTime(s.start, s.duration.toInt()), s.module, s.type);
            }
        }
    }
    return conflicts;
}

int SessionPlanner::addSession(const int moduleId, const int courseType, const QString& date, const QString& startTime, const int duration, const int weeks) {
    auto &store {dal::dataStore()};
    // Convertir la date (format dd/MM/yyyy)
    const QDate firstDate {QDate::fromString(date, "dd/MM/yyyy")};
    if (!firstDate.isValid() || weeks < 1) {
        qWarning() << "Date ou nombre de semaines invalide :" << date << weeks;
        return -1;
    }
    int firstId {-1};

    // Toutes les séances et leurs absences sont créées ensemble, ou pas du tout
    const bool ok {store.transaction([&]() {
        for (int week {}; week < weeks; ++week) {
            const QDate day {firstDate.addDays(7 * week)};
            const int sessionId {store.sessions().insert(moduleId, courseType, day, startTime, duration)};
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
