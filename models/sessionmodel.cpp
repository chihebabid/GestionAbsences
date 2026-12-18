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
    if (m_cleared) {
        m_data.clear();
        endResetModel();
        return;
    }
    // Date invalide : toutes les séances, y compris les séances passées
    m_filter.from = m_include_past ? QDate{} : QDate::currentDate();
    m_data = dal::dataStore().sessions().find(m_filter);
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

bool SessionModel::removeSession(const int index) {
    if (index < 0 || index >= m_data.size())
        return false;
    if (!dal::dataStore().sessions().remove(m_data[index].id))
        return false;
    m_current_index = -1;
    loadSessions();
    return true;
}

void SessionModel::setFilter(const int sectionId, const int semestre, const int moduleId) {
    m_filter.sectionId = sectionId;
    m_filter.semestre = semestre;
    m_filter.moduleId = moduleId;
    m_current_index = -1;
    m_cleared = false;
    loadSessions();
}

void SessionModel::clear() {
    m_cleared = true;
    m_current_index = -1;
    loadSessions();
}

int SessionModel::indexOfId(const int id) const {
    for (int i {}; i < m_data.size(); ++i)
        if (m_data[i].id == id)
            return i;
    return -1;
}

QVariantMap SessionModel::sessionInfo(const int index) const {
    if (index < 0 || index >= m_data.size())
        return {};
    const Session &s {m_data[index]};
    return {{"date", s.date}, {"start", s.start}, {"duration", s.duration.toInt()}};
}

bool SessionModel::rescheduleSession(const int index, const QString &date, const QString &startTime, const int duration) {
    if (index < 0 || index >= m_data.size())
        return false;
    const QDate _date {QDate::fromString(date, "dd/MM/yyyy")};
    if (!_date.isValid())
        return false;
    if (!dal::dataStore().sessions().reschedule(m_data[index].id, _date, startTime, duration))
        return false;
    m_current_index = -1;
    loadSessions();
    return true;
}

bool SessionModel::includePast() const {
    return m_include_past;
}

void SessionModel::setIncludePast(const bool include) {
    if (m_include_past == include)
        return;
    m_include_past = include;
    emit includePastChanged();
    loadSessions();
}


