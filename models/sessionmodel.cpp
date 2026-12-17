#include "misc.h"
#include "sessionmodel.h"
#include "datastore.h"
#include <QDebug>
#include <QDate>


SessionModel::SessionModel(QObject *parent) {}

int SessionModel::rowCount(const QModelIndex &) const {
    return m_data.size();
}

QVariant SessionModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= m_data.size())
        return {};

    const Session &s = m_data[index.row()];

    switch (role) {
    case ValueRole:
        return QString("%1 - %2 (%3) - %4 from %5 to %6").arg(s.section,s.module,s.type,s.date,s.start,am::calculateEndTime(s.start,s.duration.toInt()));
    default:
        return {};
    }
}


QHash<int, QByteArray> SessionModel::roleNames() const {
    return {
        {ValueRole, "value"}
    };
}

void SessionModel::loadSessions() {
    beginResetModel();
    m_data = dal::dataStore().sessions().findFrom(QDate::currentDate());
    for (Session &s : m_data) {
        QDate _date {QDate::fromString(s.date, "yyyy-MM-dd")};
        s.date= _date.toString("dd/MM/yyyy");
    }
    endResetModel();
}

int SessionModel::getId(const int index) const {
    if (index < 0 || index >= m_data.size())
        return -1;
    return m_data[index].id;
}

const Session& SessionModel::getSelectedSession() const {
    // Séance vide renvoyée si aucune séance n'est sélectionnée
    static const Session emptySession {-1};
    if (m_current_index < 0 || m_current_index >= m_data.size())
        return emptySession;
    return m_data[m_current_index];
}


void SessionModel::setSelectedIndex(const int index) {
    m_current_index=index;
}


