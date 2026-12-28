#include "absencemodel.h"
#include "datastore.h"
#include <QDebug>
#include <algorithm>
using am::Etudiant;
AbsenceModel::AbsenceModel(QObject *parent,SessionModel *s)
    : QAbstractTableModel{parent},m_seance{s}
{


}

int AbsenceModel::rowCount(const QModelIndex &parent) const {
    Q_UNUSED(parent);
    return m_data.size();
}

int AbsenceModel::columnCount(const QModelIndex &parent) const {
    Q_UNUSED(parent);
    return c_columncount;
}

QVariant AbsenceModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid())
        return {};
    const am::Etudiant &etud = m_data[index.row()];
    switch (role) {
    case InscriRole: return etud.inscri;
    case NomRole: return etud.nom;
    case PrenomRole: return etud.prenom;
    case PresenceRole: return etud.presence;
    case Qt::DisplayRole:
        switch (index.column()) {
        case 0: return etud.inscri;
        case 1: return etud.nom;
        case 2: return etud.prenom;
        case 3: return etud.presence;
        }
    }
    return {};
}

QHash<int, QByteArray> AbsenceModel::roleNames() const {
    return {
        {InscriRole, "inscri"},{NomRole, "nom"},
        {PrenomRole, "prenom"},
        {PresenceRole, "presence"}
    };
}

bool AbsenceModel::setData(const QModelIndex &index, const QVariant &value, int role) {
    if (!index.isValid() || index.row() >= m_data.size())
        return false;

    am::Etudiant &e = m_data[index.row()];
    switch (role) {
    case NomRole:
        e.nom = value.toString();
        emit dataChanged(index, index, {role});
        return true;
    case PresenceRole:
        return true;
    default:
        return false;
    }
}

void AbsenceModel::loadEtudiantsForSeance(const int seanceId) {
    qDebug()<<"Received seanceId: "<<seanceId;
    beginResetModel();
    m_session_id = seanceId;
    // Étudiants ajoutés à la section après la planification de la séance
    if (seanceId >= 0) {
        dal::dataStore().absences().insertMissing(seanceId);
    }
    m_data = dal::dataStore().absences().findBySession(seanceId);
    endResetModel();
    emit countsChanged();
    qDebug()<<"Size: "<<m_data.size();
}


bool AbsenceModel::setPresence(int row, int presenceId) {
    if (row < 0 || row >= m_data.size())
        return false;

    // Le modèle n'est modifié que si l'enregistrement a réussi
    if (!dal::dataStore().absences().setPresence(m_data[row].id, presenceId))
        return false;

    m_data[row].presence = presenceId;
    emitRowChanged(row);
    emit countsChanged();
    return true;
}

int AbsenceModel::markUnmarked(int presenceId) {
    if (m_session_id < 0)
        return 0;
    const int count {dal::dataStore().absences().setPresenceForSession(m_session_id, presenceId, PresenceId::Unmarked)};
    if (count <= 0)
        return 0;
    for (int row {}; row < m_data.size(); ++row) {
        if (m_data[row].presence == PresenceId::Unmarked) {
            m_data[row].presence = presenceId;
            emitRowChanged(row);
        }
    }
    emit countsChanged();
    return count;
}

bool AbsenceModel::resetPresences() {
    // -1 : quel que soit l'état actuel
    if (m_session_id < 0
        || dal::dataStore().absences().setPresenceForSession(m_session_id, PresenceId::Unmarked, -1) < 0)
        return false;
    for (int row {}; row < m_data.size(); ++row) {
        m_data[row].presence = PresenceId::Unmarked;
        emitRowChanged(row);
    }
    emit countsChanged();
    return true;
}

int AbsenceModel::count(int presenceId) const {
    return std::count_if(m_data.cbegin(), m_data.cend(), [presenceId](const Etudiant &e) { return e.presence == presenceId; });
}

// Toute la ligne dépend de la présence (couleur des étudiants non marqués)
void AbsenceModel::emitRowChanged(int row) {
    emit dataChanged(index(row, 0), index(row, c_columncount - 1), {PresenceRole});
}

const QList<Etudiant> &AbsenceModel::getListeEtudiants() const {
    return m_data;
}

SessionModel *AbsenceModel::getSeance()   const {

    return m_seance;
}


