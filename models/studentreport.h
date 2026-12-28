#ifndef STUDENTREPORT_H
#define STUDENTREPORT_H
#include "entities.h"
#include <QObject>
#include <QQmlEngine>
#include <QVariantMap>
#include <optional>

// Bilan d'un étudiant sur tous les modules d'un semestre (séances passées, tous types)
struct StudentReport {
    StudentRecord student;
    QList<StatRow> modules;
    PresenceTally total;
    // Absences, retards et absences justifiées par date
    QList<AbsenceDetail> details;

    // Vide si l'étudiant n'existe pas
    static std::optional<StudentReport> build(int studentId, int semestre);
    // Durée en clair, ex. « 4 h 30 »
    static QString hours(int minutes);
};

// Accès au bilan depuis le QML
class StudentReportModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
public:
    explicit StudentReportModel(QObject *parent = nullptr);
    // name, inscri, mail, section, modules et total (label, marked, present, absent, excused, late,
    // hours, rate), details (date, start, end, module, type, presenceId, presence, note).
    // Vide si l'étudiant n'existe pas
    Q_INVOKABLE QVariantMap report(int studentId, int semestre) const;
    // Semestre en cours : le second commence en février
    Q_INVOKABLE int currentSemestre() const;
};

#endif // STUDENTREPORT_H
