#ifndef SESSIONPLANNER_H
#define SESSIONPLANNER_H

#include <QObject>
#include <QQmlEngine>
class SessionPlanner : public QObject
{
    Q_OBJECT
    QML_ELEMENT
public:
    explicit SessionPlanner(QObject *parent = nullptr);
    // Crée la séance (répétée chaque semaine pendant weeks semaines) et une absence par étudiant.
    // Renvoie l'identifiant de la première séance, -1 en cas d'erreur
    Q_INVOKABLE int addSession(const int moduleId, const int courseType, const QString& date, const QString& startTime, const int duration, const int weeks = 1);
    // Séances de la même section qui chevaucheraient le créneau (date dd/MM/yyyy, répété weeks semaines),
    // décrites pour l'utilisateur ; excludeSessionId : séance reprogrammée, à ignorer
    Q_INVOKABLE QStringList findConflicts(const int moduleId, const QString& date, const QString& startTime,
                                          const int duration, const int weeks = 1, const int excludeSessionId = -1);
signals:
};

#endif // SESSIONPLANNER_H


