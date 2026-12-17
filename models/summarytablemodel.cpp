#include "summarytablemodel.h"
#include "datastore.h"
#include <QDate>

SummaryTableModel::SummaryTableModel(QObject *parent)
    : QAbstractTableModel{parent} {
}

int SummaryTableModel::rowCount(const QModelIndex &parent) const {
    Q_UNUSED(parent);
    return m_data.size();
}

int SummaryTableModel::columnCount(const QModelIndex &parent) const {
    Q_UNUSED(parent);
    return c_columncount;
}

QVariant SummaryTableModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid())
        return {};
    const StudentAbsence &etud = m_data[index.row()];
    switch (role) {
        case InscriRole: return etud.inscri;
        case LastNameRole: return etud.lastName;
        case FirstNameRole: return etud.firstName;
        case NbAbsenceRole: return etud.nbAbsences;
        case PercentageRole: return nbSessions() ? (etud.nbAbsences * 100.0f) / nbSessions() : 0;
        case Qt::DisplayRole:
            switch (index.column()) {
                case 0: return etud.inscri;
                case 1: return etud.lastName;
                case 2: return etud.firstName;
                case 3: return etud.nbAbsences;
                case 4: return nbSessions() ? (etud.nbAbsences * 100.0f) / nbSessions() : 0;
            }
    }
    return {};
}

QHash<int, QByteArray> SummaryTableModel::roleNames() const {
    return {
        {InscriRole, "inscri"}, {LastNameRole, "lastName"},
        {FirstNameRole, "firstName"},
        {NbAbsenceRole, "presence"}, {PercentageRole, "percentage"}
    };
}

void SummaryTableModel::loadAbsencesListForModule(const int idModule, const QVariantList &typeIds) {
    auto &store {dal::dataStore()};

    beginResetModel();
    m_data.clear();
    m_types_course.clear();
    if (typeIds.isEmpty()) {
        setNbSessions(0);
        setNbTotalSessions(0);
        endResetModel();
        return;
    }
    QList<int> types;
    for (const QVariant &id : typeIds)
        types << id.toInt();
    const QDate today {QDate::currentDate()};

    // Fill m_types_course
    m_types_course = store.courseTypes().findLabels(types).join(", ");

    setNbSessions(store.sessions().count(idModule, types, today));
    setNbTotalSessions(store.sessions().count(idModule, types));

    // Load absences per student
    const auto students {store.students().findByModule(idModule)};
    for (const StudentRecord &s : students) {
        StudentAbsence e;
        e.id = s.id;
        e.inscri = s.inscri;
        e.lastName = s.lastName;
        e.firstName = s.firstName;
        if (m_nb_sessions) {
            e.nbAbsences = store.absences().countAbsences(e.id, idModule, types, today);
        }
        m_data.push_back(e);
    }

    // Load info: section name, module, etc.
    if (const auto info {store.modules().findInfo(idModule)}) {
        m_info = *info;
    }
    endResetModel();
}

void SummaryTableModel::setNbSessions(const int nb) {
    m_nb_sessions = nb;
}

int SummaryTableModel::nbSessions() const {
    return m_nb_sessions;
}

void SummaryTableModel::setNbTotalSessions(const int nb) {
    m_nb_total_sessions = nb;
}

int SummaryTableModel::nbTotalSessions() const {
    return m_nb_total_sessions;
}

am::Info_t SummaryTableModel::getCurrentInfo() const {
    return m_info;
}

const QList<StudentAbsence> &SummaryTableModel::getStudentList() const {
    return m_data;
}

const QString SummaryTableModel::getCourseTypeList() const {
    return m_types_course;
}

