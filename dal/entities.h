#ifndef ENTITIES_H
#define ENTITIES_H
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
    int nbAbsences {0};
};

// Champs modifiables d'un étudiant
enum class StudentField { Inscri, LastName, FirstName, Mail };

#endif // ENTITIES_H
