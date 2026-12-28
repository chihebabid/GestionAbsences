#ifndef SESSIONPLANNER_H
#define SESSIONPLANNER_H

#include "entities.h"
#include <QObject>
#include <QQmlEngine>
#include <QSet>
class SessionPlanner : public QObject
{
    Q_OBJECT
    QML_ELEMENT
public:
    explicit SessionPlanner(QObject *parent = nullptr);
    // Crée la séance (répétée chaque semaine pendant weeks semaines) et une absence par étudiant.
    // skipDaysOff : sans séance les jours fériés et pendant les vacances (voir Preferences).
    // Renvoie l'identifiant de la première séance, -1 en cas d'erreur
    Q_INVOKABLE int addSession(const int moduleId, const int courseType, const QString& date, const QString& startTime,
                               const int duration, const int weeks = 1, const bool skipDaysOff = false);
    // Séances de la même section qui chevaucheraient le créneau (date dd/MM/yyyy, répété weeks semaines),
    // décrites pour l'utilisateur ; excludeSessionId : séance reprogrammée, à ignorer
    Q_INVOKABLE QStringList findConflicts(const int moduleId, const QString& date, const QString& startTime,
                                          const int duration, const int weeks = 1, const int excludeSessionId = -1,
                                          const bool skipDaysOff = false);
    // Séances prévues un jour férié ou pendant les vacances (ex. "15/10/2026 : Fête de l'Évacuation")
    Q_INVOKABLE QStringList findDaysOff(const QString& date, const int weeks = 1) const;

    // Séries (séances planifiées ensemble). followingOnly : à partir de la séance donnée.
    // {total, totalMarked, following, followingMarked} ; total 0 : séance isolée
    Q_INVOKABLE QVariantMap seriesInfo(const int sessionId) const;
    // Supprime la série et ses présences ; renvoie le nombre de séances supprimées, -1 en cas d'erreur
    Q_INVOKABLE int removeSeries(const int sessionId, const bool followingOnly);
    // Applique à la série le décalage de la séance donnée vers date, ainsi que l'horaire et la durée
    Q_INVOKABLE bool rescheduleSeries(const int sessionId, const QString& date, const QString& startTime,
                                      const int duration, const bool followingOnly);
    // Équivalents de findConflicts et findDaysOff pour une série décalée
    Q_INVOKABLE QStringList findSeriesConflicts(const int sessionId, const QString& date, const QString& startTime,
                                                const int duration, const bool followingOnly) const;
    Q_INVOKABLE QStringList findSeriesDaysOff(const int sessionId, const QString& date, const bool followingOnly) const;
private:
    // Dates des séances répétées
    static QList<QDate> occurrences(const QString& date, const int weeks, const bool skipDaysOff);
    static QStringList describeDaysOff(const QList<QDate>& dates);
    static QStringList conflictsOn(const int sectionId, const QList<QDate>& dates, const QString& startTime,
                                   const int duration, const QSet<int>& excludedIds);
    static QList<Session> series(const int sessionId, const bool followingOnly);
    // Nouvelles dates des séances quand la séance sessionId passe à date (liste vide si date invalide)
    static QList<QDate> shiftedDates(const QList<Session>& sessions, const int sessionId, const QString& date);
};

#endif // SESSIONPLANNER_H
