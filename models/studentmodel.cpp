#include "studentmodel.h"
#include <algorithm>

StudentModel::StudentModel(QObject *parent) : QAbstractTableModel{parent} {
    // Nombre d'éléments sélectionnés à recalculer à chaque changement des lignes
    connect(this, &QAbstractItemModel::dataChanged, this, &StudentModel::selectedCountChanged);
    connect(this, &QAbstractItemModel::modelReset, this, &StudentModel::selectedCountChanged);
    connect(this, &QAbstractItemModel::rowsInserted, this, &StudentModel::selectedCountChanged);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &StudentModel::selectedCountChanged);
}

int StudentModel::rowCount(const QModelIndex &parent) const {
    Q_UNUSED(parent);
    return m_data.size();
}

int StudentModel::columnCount(const QModelIndex &parent) const {
    Q_UNUSED(parent);
    return c_columncount;
}

int StudentModel::selectedCount() const {
    return std::count_if(m_data.cbegin(), m_data.cend(), [](const StudentRecord &s) { return s.selected; });
}

QVariant StudentModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_data.size()) {
        qDebug() << __PRETTY_FUNCTION__<<" - Invalid index: " << index.row();
        return {};
    }
    const StudentRecord &student {m_data[index.row()]};
    switch (role) {
        case InscriRole: return student.inscri;
        case NomRole: return student.lastName;
        case PrenomRole: return student.firstName;
        case MailRole: return student.mail;
        case SelectRole: return student.selected;
        case Qt::DisplayRole:
        switch (index.column()) {
            case 0: return student.inscri;
            case 1: return student.lastName;
            case 2: return student.firstName;
            case 3: return student.mail;
        }
    }
    return {};
}

QHash<int, QByteArray> StudentModel::roleNames() const {
    return {
        {InscriRole, "inscri"},{NomRole, "nom"},
        {PrenomRole, "prenom"},
        {MailRole, "mail"},{SelectRole,"selected"}
    };
}

Qt::ItemFlags StudentModel::flags(const QModelIndex &) const {
    return Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsEditable;
}

bool StudentModel::setData(const QModelIndex &index, const QVariant &value, int role) {
    if (!index.isValid() || index.row() >= m_data.size())
        return false;

    StudentRecord &student {m_data[index.row()]};
    const auto topLeft {index.sibling(index.row(), 0)};
    const auto bottomRight {index.sibling(index.row(), columnCount(index) - 1)};
    switch (role) {
    case NomRole:
        student.lastName = value.toString();
        emit dataChanged(topLeft, bottomRight, {role});
        return true;
    case SelectRole:
        student.selected = value.toBool();
        emit dataChanged(topLeft, bottomRight, {role});
        return true;
    default:
        return false;
    }
}

void StudentModel::setStudents(const QList<StudentRecord> &students) {
    beginResetModel();
    m_data = students;
    endResetModel();
}

void StudentModel::clearSelection() {
    for (int i {}; i < m_data.size(); ++i) {
        if (m_data[i].selected) {
            m_data[i].selected = false;
            emit dataChanged(index(i, 0), index(i, columnCount() - 1), {SelectRole});
        }
    }
}

bool StudentModel::removeRow(int row) {
    if (row < 0 || row >= m_data.size()) {
        return false;
    }
    beginRemoveRows(QModelIndex(), row, row);
    m_data.removeAt(row);
    endRemoveRows();
    return true;
}

bool StudentModel::updateStudentData(int studentId, int role, const QVariant& value) {
    for (int i {}; i < m_data.size(); ++i) {
        StudentRecord &student {m_data[i]};
        if (student.id != studentId)
            continue;
        // Mettre à jour la propriété correspondante
        switch (role) {
        case InscriRole:
            student.inscri = value.toString();
            break;
        case NomRole:
            student.lastName = value.toString();
            break;
        case PrenomRole:
            student.firstName = value.toString();
            break;
        case MailRole:
            student.mail = value.toString();
            break;
        default:
            return false;
        }
        // Toute la ligne : chaque cellule affiche une colonne différente
        emit dataChanged(index(i, 0), index(i, columnCount() - 1), {role});
        return true;
    }
    return false;
}

bool StudentModel::isSelected(int row) const {
    return row >= 0 && row < m_data.size() && m_data[row].selected;
}

int StudentModel::getStudentId(int row) const {
    // -1 si la ligne n'existe pas (ex. ligne masquée par le filtre de recherche)
    if (row < 0 || row >= m_data.size())
        return -1;
    return m_data[row].id;
}
