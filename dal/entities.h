#ifndef ENTITIES_H
#define ENTITIES_H
#include <QDate>
#include <QString>

/*
 * Entités métier, indépendantes du SGBD utilisé.
 * Elles sont échangées entre les modèles et les dépôts (repositories).
 */

struct Section {
    int id;
    QString nom;
    bool selected = false;
};

struct Module {
    int id;
    QString nom;
    bool selected = false;
};

struct CourseType {
    int id;
    QString name;
    bool hasSessions = false;
};

struct Presence {
    int id;
    QString label;
};

// Identifiants des états de présence (données initiales de la base)
namespace PresenceId {
    constexpr int Unmarked {1};
    constexpr int Present {2};
    constexpr int Absent {3};
    constexpr int Late {4};
    constexpr int Excused {5};
}

struct Session {
    int id;
    QString section;
    QString module;
    QString type;
    QString start;
    QString duration;
    QString date;   // Format "yyyy-MM-dd"
};

struct StudentRecord {
    int id;
    QString inscri;
    QString lastName;
    QString firstName;
    QString mail;
    bool selected {false};
};

struct StudentAbsence {
    int id;
    QString inscri;
    QString lastName;
    QString firstName;
    QString mail;
    int nbAbsences {0};     // Absences non justifiées (seules prises en compte dans le pourcentage)
    int nbJustified {0};    // Absences justifiées
};

// Détail d'une absence, d'un retard ou d'une absence justifiée d'un étudiant
struct AbsenceDetail {
    int absenceId;
    QString date;           // Format "yyyy-MM-dd"
    QString start;
    int duration;
    QString type;
    int presenceId;
    QString presence;
    QString note;
};

// Nombre de séances d'un étudiant pour un état de présence
struct PresenceCount {
    int presenceId;
    QString presence;
    int count;
};

// Décompte des états de présence sur les séances passées
struct PresenceTally {
    int present {};
    int absent {};
    int late {};
    int excused {};
    int unmarked {};
};

// Ligne de statistiques : un module, une section, une séance ou un étudiant
struct StatRow {
    int id {-1};
    QString label;      // Module, section, date de la séance (yyyy-MM-dd) ou nom de l'étudiant
    QString detail;     // Module et type (séance), n° d'inscription (étudiant)
    int sessions {};    // Séances effectuées : passées et pointées (au moins une présence saisie)
    int past {};        // Séances passées, pointées ou non
    int planned {};     // Séances planifiées (passées et à venir)
    int students {};    // Étudiants (section)
    PresenceTally tally;
};

// Critères de recherche des séances (-1 : pas de filtre)
struct SessionFilter {
    QDate from;          // Invalide : pas de borne inférieure
    int sectionId {-1};
    int semestre {-1};
    int moduleId {-1};
};

// Champs modifiables d'un étudiant
enum class StudentField { Inscri, LastName, FirstName, Mail };

#endif // ENTITIES_H
