#ifndef SUMMARYTABLEMODEL_H
#define SUMMARYTABLEMODEL_H
#include "sessionmodel.h"
#include "entities.h"
#include "misc.h"
#include <QAbstractTableModel>
#include <QObject>
#include <QProperty>

class SummaryTableModel : public QAbstractTableModel
{
    Q_OBJECT
    enum Roles { InscriRole = Qt::UserRole + 1,LastNameRole, FirstNameRole,NbAbsenceRole,PercentageRole,JustifiedRole,MailRole,AbsenceTextRole };
    static constexpr int c_columncount {5};

    Q_PROPERTY(int nbSessions READ nbSessions WRITE setNbSessions NOTIFY nbSessionsChanged)
    Q_PROPERTY(int nbTotalSessions READ nbTotalSessions WRITE setNbTotalSessions NOTIFY nbSessionsChanged)
    // Séances passées dont l'appel n'a pas été fait (non comptées comme effectuées)
    Q_PROPERTY(int nbUnmarkedSessions READ nbUnmarkedSessions NOTIFY nbSessionsChanged)
public:
    explicit SummaryTableModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    Q_INVOKABLE void loadAbsencesListForModule(const int idModule,const QVariantList &typeIds);
    void setNbSessions(const int);
    int nbSessions() const;
    void setNbTotalSessions(const int);
    int nbTotalSessions() const;
    int nbUnmarkedSessions() const;
    // Pourcentage d'absences de l'étudiant, selon les règles des préférences (comme StatisticsModel)
    double absencePercentage(const StudentAbsence &student) const;
    // Absences en clair : nombre, heures (calcul en volume horaire), justifiées et retards (s'ils comptent)
    QString absenceText(const StudentAbsence &student) const;
    am::Info_t getCurrentInfo() const;
    const QList<StudentAbsence> &getStudentList() const;
    const QString getCourseTypeList() const;
    // Recharger avec le module et les types de séances courants
    Q_INVOKABLE void reload();
    // Absences, retards et absences justifiées de l'étudiant affiché à la ligne row
    Q_INVOKABLE QVariantList absenceDetails(int row) const;
    // Répartition des séances passées de l'étudiant affiché à la ligne row, par état de présence
    Q_INVOKABLE QVariantList presenceStats(int row) const;
    Q_INVOKABLE bool setAbsenceNote(int absenceId, const QString &note);
    // Justifier (ou non) une absence ; la synthèse est recalculée
    Q_INVOKABLE bool setAbsenceJustified(int absenceId, bool justified);
    // Identifiant de l'étudiant de la ligne row, -1 si elle n'existe pas
    Q_INVOKABLE int studentId(int row) const;
    // Adresses e-mail des étudiants dont le pourcentage d'absences dépasse threshold
    Q_INVOKABLE QStringList mailsAbove(double threshold) const;
    // Mêmes étudiants, pour un message individuel : [{name, mail, rate}]
    Q_INVOKABLE QVariantList studentsAbove(double threshold) const;
    // Noms des étudiants au-delà de threshold sans adresse e-mail (absents des listes ci-dessus)
    Q_INVOKABLE QStringList withoutMailAbove(double threshold) const;
    // Copie ces adresses ; renvoie leur nombre (0 : presse-papiers inchangé)
    Q_INVOKABLE int copyMailsAbove(double threshold) const;
    Q_INVOKABLE QString moduleName() const;
signals:
    void nbSessionsChanged();
private:
    QList<StudentAbsence> m_data;
    am::Info_t m_info;
    QString m_types_course;
    int m_module_id {-1};
    QVariantList m_type_ids;
    Q_OBJECT_BINDABLE_PROPERTY_WITH_ARGS(SummaryTableModel,int,m_nb_sessions,0,&SummaryTableModel::nbSessionsChanged)
    Q_OBJECT_BINDABLE_PROPERTY_WITH_ARGS(SummaryTableModel,int,m_nb_total_sessions,0,&SummaryTableModel::nbSessionsChanged)
    Q_OBJECT_BINDABLE_PROPERTY_WITH_ARGS(SummaryTableModel,int,m_nb_unmarked_sessions,0,&SummaryTableModel::nbSessionsChanged)

};

#endif // SUMMARYTABLEMODEL_H


