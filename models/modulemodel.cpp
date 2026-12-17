#include "modulemodel.h"
#include "datastore.h"
#include <QDebug>
#include <algorithm>

ModuleModel::ModuleModel(QObject *parent)
    : QAbstractListModel{parent}
{
    // Nombre d'éléments sélectionnés à recalculer à chaque changement des lignes
    connect(this, &QAbstractItemModel::dataChanged, this, &ModuleModel::selectedCountChanged);
    connect(this, &QAbstractItemModel::modelReset, this, &ModuleModel::selectedCountChanged);
    connect(this, &QAbstractItemModel::rowsInserted, this, &ModuleModel::selectedCountChanged);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &ModuleModel::selectedCountChanged);
}

int ModuleModel::selectedCount() const {
    return std::count_if(m_modules.cbegin(), m_modules.cend(), [](const Module &m) { return m.selected; });
}

int ModuleModel::rowCount(const QModelIndex &parent) const {
    return m_modules.size();
}

QVariant ModuleModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= m_modules.size())
        return {};

    const Module &s = m_modules[index.row()];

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

bool ModuleModel::setData(const QModelIndex &index, const QVariant &value, int role) {
    if (!index.isValid() || index.row() >= m_modules.size())
        return false;

    Module &s = m_modules[index.row()];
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

Qt::ItemFlags ModuleModel::flags(const QModelIndex &) const {
    return Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsEditable;
}

QHash<int, QByteArray> ModuleModel::roleNames() const {
    return {
        {ValeurRole, "valeur"},
        {SelectedRole, "selected"}, { NameRole, "name" }
    };
}

void ModuleModel::loadModulesForSection(const int sectionId,const int semestre) {
    qDebug()<<"Section: "<<sectionId<<" Semestre: "<<semestre;
    beginResetModel();
    m_modules = dal::dataStore().modules().findBySection(sectionId, semestre);
    endResetModel();
}

void ModuleModel::addModuleForSection(const QString &nom,const int sectionId,const int semestre,const int annee) {
    if (nom.trimmed().isEmpty()) return;
    qDebug()<<"Section: "<<sectionId;
    if (!dal::dataStore().modules().addToSection(nom, sectionId, annee, semestre)) {
        emit errorOccurred("Impossible d'ajouter le module « " + nom + " » : " + dal::dataStore().lastError());
        return ;
    }

    loadModulesForSection(sectionId,semestre);
}

void ModuleModel::deleteSelected() {
    QList<int> rowsToDelete;

    for (int i = 0; i < m_modules.size(); ++i) {
        if (m_modules[i].selected) {
            if (dal::dataStore().modules().remove(m_modules[i].id)) {
                rowsToDelete.prepend(i); // supprimer en ordre inverse
            } else {
                emit errorOccurred("Impossible de supprimer le module « " + m_modules[i].nom + " » : " + dal::dataStore().lastError());
            }
        }
    }

    for (int i : rowsToDelete) {
        beginRemoveRows(QModelIndex(), i, i);
        m_modules.removeAt(i);
        endRemoveRows();
    }
}

void ModuleModel::clearSelection() {
    for (int i {}; i < m_modules.size(); ++i) {
        if (m_modules[i].selected) {
            m_modules[i].selected = false;
            emit dataChanged(index(i), index(i), {SelectedRole});
        }
    }
}

void ModuleModel::updateModule(int index, const QString &nouveauNom) {
    if (index < 0 || index >= m_modules.size()) return;
    const QString nom {nouveauNom.trimmed()};
    Module &s = m_modules[index];
    if (nom.isEmpty() || nom == s.nom) return;

    if (dal::dataStore().modules().rename(s.id, nom)) {
        s.nom = nom;
        // Même valeur sous deux rôles : les ComboBox utilisent "name"
        emit dataChanged(this->index(index), this->index(index), {ValeurRole, NameRole});
    } else {
        emit errorOccurred("Impossible de renommer le module : " + dal::dataStore().lastError());
    }
}

int ModuleModel::indexOfId(const int id) const {
    for (int i {}; i < m_modules.size(); ++i)
        if (m_modules[i].id == id)
            return i;
    return -1;
}

int ModuleModel::getId(const int index) {
    // -1 si aucun module n'est sélectionné (index invalide)
    if (index < 0 || index >= m_modules.size())
        return -1;
    return m_modules[index].id;
}

