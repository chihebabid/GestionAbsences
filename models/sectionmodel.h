#ifndef SECTIONMODEL_H
#define SECTIONMODEL_H

#include "entities.h"
#include <QAbstractListModel>
#include <QList>
#include <QQmlEngine>


class SectionModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    // Nombre d'éléments sélectionnés (active le bouton Supprimer)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectedCountChanged)
public:
    enum Roles {
        ValeurRole = Qt::UserRole + 1,
        SelectedRole,
        NameRole
    };

    explicit SectionModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QHash<int, QByteArray> roleNames() const override;


    Q_INVOKABLE void insertSection(const QString &nom);
    Q_INVOKABLE void updateSection(int index, const QString &nouveauNom);
    Q_INVOKABLE void deleteSelected();
    Q_INVOKABLE void clearSelection();
    int selectedCount() const;
    Q_INVOKABLE int getSectionId(int indexModel) const;
    Q_INVOKABLE int indexOfId(int id) const;
    Q_INVOKABLE QStringList names() const;
public slots:
    void loadSections();
    // Liste vide (base fermée)
    void clear();
signals:
    void errorOccurred(const QString &message);
    void selectedCountChanged();
private:
    QList<Section> m_sections;
};

#endif // SECTIONMODEL_H

