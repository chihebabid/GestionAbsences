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
    int moduleId {-1};
    int sectionId {-1};
    int semestre {1};
    int serieId {-1};       // Séances planifiées ensemble (répétition), -1 : séance isolée
    bool marked {false};    // Appel fait : au moins une présence saisie
};

struct StudentRecord {
    int id;
    QString inscri;
    QString lastName;
    QString firstName;
    QString mail;
    bool selected {false};
    QString section;        // Renseignée par IStudentRepository::find() seulement
};

// Décompte des états de présence sur les séances passées
struct PresenceTally {
    int present {};
    int absent {};
    int late {};
    int excused {};
    int unmarked {};
    // Durées correspondantes, en minutes (marked : tous les états sauf non marqué)
    int absentMinutes {};
    int lateMinutes {};
    int markedMinutes {};
    // Présences saisies
    int marked() const { return present + absent + late + excused; }
    PresenceTally &operator+=(const PresenceTally &t) {
        present += t.present;
        absent += t.absent;
        late += t.late;
        excused += t.excused;
        unmarked += t.unmarked;
        absentMinutes += t.absentMinutes;
        lateMinutes += t.lateMinutes;
        markedMinutes += t.markedMinutes;
        return *this;
    }
};

struct StudentAbsence {
    int id;
    QString inscri;
    QString lastName;
    QString firstName;
    QString mail;
    int nbAbsences {0};     // Absences non justifiées (seules prises en compte dans le pourcentage)
    int nbJustified {0};    // Absences justifiées
    PresenceTally tally;    // Décompte complet, pour le calcul du taux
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
    QString module;         // Renseigné par IAbsenceRepository::findDetailsForStudent() seulement
};

// Nombre de séances d'un étudiant pour un état de présence
struct PresenceCount {
    int presenceId;
    QString presence;
    int count;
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
    QDate to;            // Invalide : pas de borne supérieure
    int sectionId {-1};
    int semestre {-1};
    int moduleId {-1};
    int serieId {-1};
    int sessionId {-1};
};

// Présences d'un étudiant dans un module
struct StudentModuleTally {
    int studentId {-1};
    int moduleId {-1};
    QString student;
    QString section;
    QString module;
    PresenceTally tally;
    int semestre {1};
};

// Champs modifiables d'un étudiant
enum class StudentField { Inscri, LastName, FirstName, Mail };

#endif // ENTITIES_H
