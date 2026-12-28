#ifndef AGENDAMODEL_H
#define AGENDAMODEL_H
#include "entities.h"
#include <QObject>
#include <QQmlEngine>
#include <QVariantList>

// Séances pour l'onglet Calendrier et alertes de l'Accueil.
// Les dates sont échangées avec le QML sous forme de texte aaaa-mm-jj (pas de fuseau horaire)
class AgendaModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
public:
    explicit AgendaModel(QObject *parent = nullptr);
    // Séances entre deux dates incluses (sectionId -1 : toutes les sections). Chaque élément :
    // id, section, module, type, date, start, end (hh:mm), begin, duration (minutes),
    // state ("marked" : pointée, "missing" : passée sans appel, "planned" : à venir),
    // sectionId, semestre, moduleId
    Q_INVOKABLE QVariantList sessions(const QString &from, const QString &to, int sectionId = -1) const;
    // Jours fériés et vacances entre deux dates incluses : {"aaaa-mm-jj": libellé}
    Q_INVOKABLE QVariantMap daysOff(const QString &from, const QString &to) const;
    // Séances passées sans appel, de la plus ancienne à la plus récente (mêmes éléments que sessions())
    Q_INVOKABLE QVariantList missingSessions() const;
    // Étudiants au-dessus du seuil critique dans un module : studentId, semestre, student, section, module, rate,
    // recent (seuil dépassé depuis moins d'une semaine). Dépassements récents en premier
    Q_INVOKABLE QVariantList criticalStudents() const;
private:
    static QVariantMap toMap(const Session &s);
};

#endif // AGENDAMODEL_H
