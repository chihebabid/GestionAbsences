#include "coursetypemodel.h"
#include "datastore.h"

CourseTypeModel::CourseTypeModel(QObject *parent)
    : QAbstractListModel{parent}
{}

int CourseTypeModel::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return m_data.count();
}

QVariant CourseTypeModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_data.size())
        return QVariant();

    const CourseType &tc = m_data[index.row()];
    switch (role) {
    case IdRole: return tc.id;
    case NameRole: return tc.name;
    case HasSessionsRole: return tc.hasSessions;
    default: return QVariant();
    }
}

QHash<int, QByteArray> CourseTypeModel::roleNames() const
{
    return {
        { IdRole, "id" },
        { NameRole, "name" },
        { HasSessionsRole, "hasSessions" }
    };
}

int CourseTypeModel::getId(int index) const
{
    return (index >= 0 && index < m_data.size()) ? m_data[index].id : -1;
}

QString CourseTypeModel::getName(int index) const
{
    return (index >= 0 && index < m_data.size()) ? m_data[index].name : QString();
}

void CourseTypeModel::load()
{
    beginResetModel();
    m_data = dal::dataStore().courseTypes().findAll();
    endResetModel();
}

void CourseTypeModel::loadCourseTypesForModule(const int idModule) {
    beginResetModel();
    // Charger tous les types, avec les séances planifiées dans le module donné
    m_data = dal::dataStore().courseTypes().findAllForModule(idModule);
    endResetModel();
}


