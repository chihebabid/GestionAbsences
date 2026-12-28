#ifndef PREFERENCES_H
#define PREFERENCES_H
#include "entities.h"
#include "holidays.h"
#include <QObject>
#include <QUrl>
#include <QVariantMap>

/*
 * Préférences de l'utilisateur (QSettings), communes à toutes les bases :
 * seuils d'alerte, calcul du taux d'absence, modèle d'e-mail, jours fériés et vacances.
 */
class Preferences : public QObject {
    Q_OBJECT
    // Seuils du taux d'absence, en %
    Q_PROPERTY(int warningThreshold READ warningThreshold NOTIFY changed)
    Q_PROPERTY(int criticalThreshold READ criticalThreshold NOTIFY changed)
    // Taux calculé en heures d'absence (faux : en nombre de séances)
    Q_PROPERTY(bool hourly READ hourly NOTIFY changed)
    // Nombre de retards équivalant à une absence (0 : retards non comptés)
    Q_PROPERTY(int latePerAbsence READ latePerAbsence NOTIFY changed)
    // Modèle d'e-mail d'avertissement ; variables {module}, {taux} et {seuil}
    Q_PROPERTY(QString mailSubject READ mailSubject NOTIFY changed)
    Q_PROPERTY(QString mailBody READ mailBody NOTIFY changed)
    // Pays des jours fériés (vide : aucun)
    Q_PROPERTY(QString country READ country NOTIFY changed)
    Q_PROPERTY(QStringList countries READ countries CONSTANT)
    // Apparence : "light", "dark" ou "system"
    Q_PROPERTY(QString theme READ theme NOTIFY changed)
    // Règle de calcul du taux, en clair
    Q_PROPERTY(QString rateDefinition READ rateDefinition NOTIFY changed)
public:
    static Preferences &instance();

    int warningThreshold() const { return m_warning; }
    int criticalThreshold() const { return m_critical; }
    bool hourly() const { return m_hourly; }
    int latePerAbsence() const { return m_latePerAbsence; }
    QString mailSubject() const { return m_mailSubject; }
    QString mailBody() const { return m_mailBody; }
    QString country() const { return m_country; }
    QString theme() const { return m_theme; }
    QStringList countries() const;
    QString rateDefinition() const;

    // Taux d'absence en %, selon les règles choisies. Un retard compte pour une fraction d'absence
    // (1/N) : les taux restent cohérents entre un étudiant, un module et une section
    double absenceRate(const PresenceTally &tally) const;

    // Jours fériés (hors jours travaillés) et vacances entre from et to
    QList<am::DayOff> daysOff(const QDate &from, const QDate &to) const;
    // Libellé du jour férié ou des vacances, vide si le jour est ouvré
    Q_INVOKABLE QString dayOffLabel(const QDate &date) const;

    // Édition dans la boîte de dialogue des préférences (dates au format jj/mm/aaaa).
    // Jours fériés du pays entre deux dates : [{date, label, approximate, excluded}]
    Q_INVOKABLE QVariantList holidays(const QString &country, int startYear) const;
    // Périodes de vacances : [{from, to, label}]
    Q_INVOKABLE QVariantList periods() const;
    Q_INVOKABLE QVariantMap defaults() const;
    // Vérifie une période saisie : message d'erreur, vide si elle est valide
    Q_INVOKABLE QString checkPeriod(const QString &from, const QString &to) const;
    // Jours fériés et vacances d'un fichier iCalendar pour l'année universitaire startYear :
    // {error, days : [{from, to, label, observance}], timed, outside, partial}. Rien n'est enregistré
    Q_INVOKABLE QVariantMap readCalendar(const QUrl &file, int startYear) const;
    // Clés : warningThreshold, criticalThreshold, hourly, latePerAbsence, mailSubject, mailBody,
    // theme, country, holidays (éléments de holidays()), resetHolidays (oublier d'abord tous les jours
    // travaillés) et periods ; les clés absentes sont conservées
    Q_INVOKABLE void save(const QVariantMap &values);
signals:
    void changed();
private:
    explicit Preferences(QObject *parent = nullptr);
    void load();
    int m_warning {15};
    int m_critical {30};
    bool m_hourly {false};
    int m_latePerAbsence {0};
    QString m_mailSubject;
    QString m_mailBody;
    QString m_country;
    QString m_theme;
    // Jours fériés travaillés malgré tout (ex. date de l'Aïd décalée d'un jour), format aaaa-mm-jj
    QStringList m_workedHolidays;
    QList<am::DayOff> m_periods;
};

#endif // PREFERENCES_H
