#include "sessionplanner.h"
#include "datastore.h"
#include <QDate>
#include <QDebug>
SessionPlanner::SessionPlanner(QObject *parent)
    : QObject{parent}
{}


bool SessionPlanner::addSession(const int moduleId, const int courseType, const QString& date, const QString& startTime, const int duration) {
    auto &store {dal::dataStore()};
    // Convertir la date (format dd/MM/yyyy)
    QDate _date {QDate::fromString(date, "dd/MM/yyyy")};

    const int sessionId {store.sessions().insert(moduleId, courseType, _date, startTime, duration)};
    if (sessionId < 0) {
        qWarning()<<"module_id: "<<moduleId<<" type_id:"<<courseType<<" date: "<<_date<<" duree: "<<duration;
        return false;
    }

    // Étape 1 : Trouver la section associée au module
    const int sectionId {store.modules().findSectionId(moduleId)};
    if (sectionId < 0) {
        return false;
    }

    // Étape 2 : Récupérer les étudiants de cette section
    const auto students {store.students().findBySection(sectionId)};
    if (!store.lastError().isEmpty()) {
        return false;
    }

    // Étape 3 : Insérer une absence pour chaque étudiant
    const int defaultPresenceId {1};
    for (const StudentRecord &student : students) {
        if (!store.absences().insert(sessionId, student.id, defaultPresenceId, _date)) {
            qWarning() << "Erreur lors de l'ajout d'une absence pour l'étudiant ID" << student.id;
            // Continuer ou return false selon la politique
        }
    }
    return true;
}



