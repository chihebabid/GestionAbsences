#ifndef STATISTICSMODEL_H
#define STATISTICSMODEL_H
#include "entities.h"
#include <QObject>
#include <QQmlEngine>
#include <QVariantList>

// Statistiques de présence pour l'onglet Statistiques.
// Taux d'absence = absences non justifiées / présences saisies (présent, absent, retard, justifié)
class StatisticsModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
public:
    explicit StatisticsModel(QObject *parent = nullptr);
    // Séances : sessions (effectuées = passées et pointées), past (passées), planned (planifiées)
    // Chaque élément : id, label, detail, sessions, past, planned, students, present, absent,
    // late, excused, unmarked, marked (présences saisies), rate (taux d'absence en %)
    Q_INVOKABLE QVariantList moduleStats(int sectionId, int semestre) const;
    Q_INVOKABLE QVariantList sectionStats(int semestre) const;
    Q_INVOKABLE QVariantList sessionStats(int sectionId, int semestre, int moduleId) const;
    // Étudiants triés du plus absent au moins absent
    Q_INVOKABLE QVariantList studentStats(int sectionId, int semestre, int moduleId) const;
    // Chiffres clés de la sélection (moduleId -1 : tous les modules de la section) :
    // sessions, past, planned, students, rate, above15, above30 et le décompte des états
    Q_INVOKABLE QVariantMap overview(int sectionId, int semestre, int moduleId) const;
private:
    static QVariantMap toMap(const StatRow &row);
    static QVariantList toList(const QList<StatRow> &rows);
};

#endif // STATISTICSMODEL_H
