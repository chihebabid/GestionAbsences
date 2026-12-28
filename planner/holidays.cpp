#include "holidays.h"
#include <QCalendar>
#include <QStringList>
#include <algorithm>

namespace {
    const QString c_tunisia {"Tunisie"};

    struct Feast {
        int month;
        int day;
        int days;   // Nombre de jours fériés consécutifs
        const char *label;
    };

    // Décret présidentiel n° 2021-223 du 7 décembre 2021
    const Feast c_tunisiaFixed[] {
        {1, 1, 1, "Nouvel An"},
        {3, 20, 1, "Fête de l'Indépendance"},
        {4, 9, 1, "Journée des Martyrs"},
        {5, 1, 1, "Fête du Travail"},
        {7, 25, 1, "Fête de la République"},
        {8, 13, 1, "Fête de la Femme"},
        {10, 15, 1, "Fête de l'Évacuation"},
        {12, 17, 1, "Fête de la Révolution"},
    };
    // Mois et jour du calendrier hégirien
    const Feast c_tunisiaIslamic[] {
        {1, 1, 1, "Ras el-Am el-Hijri"},
        {3, 12, 1, "Mouled"},
        {10, 1, 3, "Aïd el-Fitr"},
        {12, 10, 2, "Aïd el-Idha"},
    };
}

namespace am {
    QStringList holidayCountries() {
        return {c_tunisia};
    }

    QList<DayOff> publicHolidays(const QString &country, const QDate &from, const QDate &to) {
        QList<DayOff> result;
        if (country != c_tunisia || !from.isValid() || !to.isValid())
            return result;
        auto add = [&](const QDate &first, const Feast &feast, bool approximate) {
            for (int i {}; i < feast.days; ++i) {
                const QDate day {first.addDays(i)};
                if (day < from || day > to)
                    continue;
                QString label {QString::fromUtf8(feast.label)};
                if (feast.days > 1)
                    label += QString(" (jour %1)").arg(i + 1);
                result.append({day, day, label, approximate});
            }
        };
        for (int year {from.year()}; year <= to.year(); ++year)
            for (const Feast &feast : c_tunisiaFixed)
                add(QDate(year, feast.month, feast.day), feast, false);

        const QCalendar islamic {QCalendar::System::IslamicCivil};
        if (islamic.isValid()) {
            const int first {islamic.partsFromDate(from).year};
            const int last {islamic.partsFromDate(to).year};
            for (int year {first}; year <= last; ++year)
                for (const Feast &feast : c_tunisiaIslamic)
                    add(islamic.dateFromParts(year, feast.month, feast.day), feast, true);
        }
        std::stable_sort(result.begin(), result.end(), [](const DayOff &a, const DayOff &b) { return a.from < b.from; });
        return result;
    }

    QList<DayOff> universityVacations(const QString &country) {
        if (country != c_tunisia)
            return {};
        // Calendrier du ministère de l'Enseignement supérieur (lendemain du dernier jour de cours).
        // Les années suivantes sont à ajouter ici ou dans les Préférences
        return {
            {QDate(2026, 12, 13), QDate(2026, 12, 27), "Vacances d'hiver"},
            {QDate(2027, 3, 20), QDate(2027, 4, 4), "Vacances de printemps"},
        };
    }
}
