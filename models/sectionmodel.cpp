#include "sectionmodel.h"
#include "datastore.h"
#include <QDebug>
#include <algorithm>

SectionModel::SectionModel(QObject *parent)
    : QAbstractListModel(parent)
{
    //openDatabase();
    //loadSections();
    // Nombre d'éléments sélectionnés à recalculer à chaque changement des lignes
    connect(this, &QAbstractItemModel::dataChanged, this, &SectionModel::selectedCountChanged);
    connect(this, &QAbstractItemModel::modelReset, this, &SectionModel::selectedCountChanged);
    connect(this, &QAbstractItemModel::rowsInserted, this, &SectionModel::selectedCountChanged);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &SectionModel::selectedCountChanged);
}

int SectionModel::selectedCount() const {
    return std::count_if(m_sections.cbegin(), m_sections.cend(), [](const Section &s) { return s.selected; });
}

int SectionModel::rowCount(const QModelIndex &) const {
    return m_sections.size();
}

QVariant SectionModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= m_sections.size())
        return {};

    const Section &s = m_sections[index.row()];

    switch (role) {
    case ValeurRole:
    case NameRole:
        return s.nom;
    case SelectedRole:
        return s.selected;
    default:
        return {};
    }
}

bool SectionModel::setData(const QModelIndex &index, const QVariant &value, int role) {
    if (!index.isValid() || index.row() >= m_sections.size())
        return false;

    Section &s = m_sections[index.row()];
    switch (role) {
    case ValeurRole:
        s.nom = value.toString();
        // Même valeur sous deux rôles : les ComboBox utilisent "name"
        emit dataChanged(index, index, {ValeurRole, NameRole});
        return true;
    case SelectedRole:
        s.selected = value.toBool();
        emit dataChanged(index, index, {role});
        return true;
    default:
        return false;
    }
}

Qt::ItemFlags SectionModel::flags(const QModelIndex &) const {
    return Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsEditable;
}

QHash<int, QByteArray> SectionModel::roleNames() const {
    return {
        {ValeurRole, "valeur"},
        {SelectedRole, "selected"}, { NameRole, "name" }
    };
}

void SectionModel::loadSections() {
    beginResetModel();
    m_sections = dal::dataStore().sections().findAll();
    endResetModel();
}

void SectionModel::clear() {
    beginResetModel();
    m_sections.clear();
    endResetModel();
}

void SectionModel::insertSection(const QString &nom) {
    if (nom.trimmed().isEmpty()) return;

    if (!dal::dataStore().sections().insert(nom)) {
        emit errorOccurred("Impossible d'ajouter la section « " + nom + " » (nom déjà utilisé ?) : " + dal::dataStore().lastError());
        return;
    }

    loadSections();
}

void SectionModel::updateSection(int index, const QString &nouveauNom) {
    if (index < 0 || index >= m_sections.size()) return;
    const QString nom {nouveauNom.trimmed()};
    Section &s = m_sections[index];
    if (nom.isEmpty() || nom == s.nom) return;

    if (dal::dataStore().sections().rename(s.id, nom)) {
        s.nom = nom;
        // Même valeur sous deux rôles : les ComboBox utilisent "name"
        emit dataChanged(this->index(index), this->index(index), {ValeurRole, NameRole});
    } else {
        emit errorOccurred("Impossible de renommer la section : " + dal::dataStore().lastError());
    }
}

void SectionModel::deleteSelected() {
    QList<int> rowsToDelete;

    for (int i = 0; i < m_sections.size(); ++i) {
        if (m_sections[i].selected) {
            if (dal::dataStore().sections().remove(m_sections[i].id)) {
                rowsToDelete.prepend(i); // supprimer en ordre inverse
            } else {
                emit errorOccurred("La section « " + m_sections[i].nom + " » contient des étudiants : "
                                   "supprimez-les avant de supprimer la section.");
            }
        }
    }

    for (int i : rowsToDelete) {
        beginRemoveRows(QModelIndex(), i, i);
        m_sections.removeAt(i);
        endRemoveRows();
    }
}
void SectionModel::clearSelection() {
    for(size_t i{};i<m_sections.size();++i) {
        m_sections[i].selected=false;
         emit dataChanged(index(i), index(i), {SelectedRole});
    }
}


int SectionModel::getSectionId(int indexModel) const {
    qDebug()<<"IndexModel: "<<indexModel;
    if (indexModel < 0 || indexModel >= m_sections.size())
        return -1;
    qDebug()<<"Id: "<<m_sections[indexModel].id;
    return m_sections[indexModel].id;
}

int SectionModel::indexOfId(int id) const {
    for (int i {}; i < m_sections.size(); ++i)
        if (m_sections[i].id == id)
            return i;
    return -1;
}

QStringList SectionModel::names() const {
    QStringList names;
    for (const Section &s : m_sections)
        names << s.nom;
    return names;
}
