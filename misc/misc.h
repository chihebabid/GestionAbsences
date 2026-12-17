#ifndef MISC_H
#define MISC_H
#include <QString>
namespace am {

    struct DBInfo {
        QString dbName;
    };
    extern struct DBInfo dbInfo;

    struct Etudiant {
        int id;
        QString inscri;
        QString nom;
        QString prenom;
        int presence;
    };

    QString calculateEndTime(const QString &start, const int minutes);

    struct Info_t {
        QString section;
        QString module;
        int semestre;
    };

}
#endif // MISC_H

