#ifndef ICALENDAR_H
#define ICALENDAR_H
#include "entities.h"
#include "holidays.h"
#include <QByteArray>
#include <QList>

namespace am {
    // Séances au format iCalendar (RFC 5545), pour Google Agenda, Outlook, Apple, Thunderbird...
    // startYear (début de l'année universitaire) distingue les séances des différentes bases :
    // une séance garde le même identifiant d'un export à l'autre
    QByteArray toICalendar(const QList<Session> &sessions, int startYear);

    // Jour férié ou vacances lu dans un calendrier
    struct CalendarDay {
        DayOff day;
        // Simple célébration selon le calendrier (ex. fête des mères) : en principe travaillé
        bool observance {false};
    };
    struct CalendarImport {
        bool valid {false};         // Faux : ce n'est pas un fichier iCalendar
        QList<CalendarDay> days;    // Triés par date, sans doublon
        int timed {};               // Événements ignorés : à heure fixe (cours, rendez-vous)
        int outside {};             // Événements ignorés : hors de la période demandée
        int partial {};             // Répétitions non annuelles : première date seulement
    };
    // Journées entières du calendrier entre from et to
    CalendarImport readICalendar(const QByteArray &data, const QDate &from, const QDate &to);
}

#endif // ICALENDAR_H
