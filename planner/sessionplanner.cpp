#include "sessionplanner.h"
#include "datastore.h"
#include <QDate>
#include <QDebug>
SessionPlanner::SessionPlanner(QObject *parent)
    : QObject{parent}
{}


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
