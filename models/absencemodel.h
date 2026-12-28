#ifndef ABSENCEMODEL_H
#define ABSENCEMODEL_H
#include "misc.h"
#include "sessionmodel.h"
#include <QAbstractTableModel>
#include <QObject>

class AbsenceModel : public QAbstractTableModel {
    Q_OBJECT

    enum Roles { InscriRole = Qt::UserRole + 1,NomRole, PrenomRole,PresenceRole };
    static constexpr int c_columncount {4};
    // Résumé de l'appel de la séance affichée
    Q_PROPERTY(int presentCount READ presentCount NOTIFY countsChanged)
    Q_PROPERTY(int absentCount READ absentCount NOTIFY countsChanged)
    Q_PROPERTY(int lateCount READ lateCount NOTIFY countsChanged)
    Q_PROPERTY(int excusedCount READ excusedCount NOTIFY countsChanged)
    Q_PROPERTY(int unmarkedCount READ unmarkedCount NOTIFY countsChanged)
public:

    explicit AbsenceModel(QObject *parent = nullptr,SessionModel *s=nullptr);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;

    Q_INVOKABLE bool setPresence(int row, int presenceId);
    // Affecte presenceId aux étudiants non encore marqués ; renvoie leur nombre
    Q_INVOKABLE int markUnmarked(int presenceId);
    // Efface l'appel : tous les étudiants redeviennent non marqués
    Q_INVOKABLE bool resetPresences();
    Q_INVOKABLE void loadEtudiantsForSeance(const int seanceId);
    const QList<am::Etudiant> &getListeEtudiants() const;
    SessionModel *getSeance() const;
    int presentCount() const { return count(PresenceId::Present); }
    int absentCount() const { return count(PresenceId::Absent); }
    int lateCount() const { return count(PresenceId::Late); }
    int excusedCount() const { return count(PresenceId::Excused); }
    int unmarkedCount() const { return count(PresenceId::Unmarked); }
signals:
    void countsChanged();

private:
    QList<am::Etudiant> m_data;
    SessionModel* m_seance;
    int m_session_id {-1};
    void emitRowChanged(int row);
    int count(int presenceId) const;
};

#endif // ABSENCEMODEL_H

