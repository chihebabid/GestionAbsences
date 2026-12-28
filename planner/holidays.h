#ifndef HOLIDAYS_H
#define HOLIDAYS_H
#include <QDate>
#include <QList>
#include <QString>

namespace am {
    // Jour férié ou période de vacances (from = to pour un seul jour)
    struct DayOff {
        QDate from;
        QDate to;
        QString label;
        // Fête religieuse : date calculée, à un jour près (observation de la lune)
        bool approximate {false};
    };

    // Pays dont les jours fériés sont connus (le premier est le pays par défaut)
    QStringList holidayCountries();
    // Jours fériés du pays entre from et to, triés par date (liste vide si pays inconnu)
    QList<DayOff> publicHolidays(const QString &country, const QDate &from, const QDate &to);
    // Vacances universitaires connues du pays
    QList<DayOff> universityVacations(const QString &country);
}
#endif // HOLIDAYS_H
