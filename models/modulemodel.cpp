#include "modulemodel.h"
#include "datastore.h"
#include <QDebug>

ModuleModel::ModuleModel(QObject *parent)
    : QAbstractListModel{parent}
{}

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
        emit dataChanged(index, index, {role});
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
    if (nouveauNom.trimmed().isEmpty()) return;

    Module &s = m_modules[index];

    if (dal::dataStore().modules().rename(s.id, nouveauNom)) {
        s.nom = nouveauNom;
        emit dataChanged(this->index(index), this->index(index), {ValeurRole});
    }
}

int ModuleModel::indexOfId(const int id) const {
    for (int i {}; i < m_modules.size(); ++i)
        if (m_modules[i].id == id)
            return i;
    return -1;
}

int ModuleModel::getId(const int index) {
    return m_modules[index].id;
}

