#ifndef STUDENTFILTERPROXYMODEL_H
#define STUDENTFILTERPROXYMODEL_H

#include <QObject>
#include <QQmlEngine>
#include <QSortFilterProxyModel>

/*
 * Recherche et tri d'une liste d'étudiants affichée dans un tableau.
 * La recherche ignore la casse et les accents ; elle porte sur les rôles
 * listés dans searchRoles (ex. ["inscri", "nom", "prenom"]).
 * Les lignes passées au modèle source doivent être converties avec sourceRow().
 */
class StudentFilterProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString filterText READ filterText WRITE setFilterText NOTIFY filterTextChanged)
    Q_PROPERTY(QStringList searchRoles READ searchRoles WRITE setSearchRoles NOTIFY searchRolesChanged)
    Q_PROPERTY(int sortedColumn READ sortColumn NOTIFY sortChanged)
    Q_PROPERTY(bool descending READ descending NOTIFY sortChanged)
public:
    explicit StudentFilterProxyModel(QObject *parent = nullptr);

    QString filterText() const;
    void setFilterText(const QString &text);
    QStringList searchRoles() const;
    void setSearchRoles(const QStringList &roles);
    bool descending() const;

    // Ligne du modèle source correspondant à une ligne affichée
    Q_INVOKABLE int sourceRow(int proxyRow) const;
    // Clic sur un en-tête : tri croissant, puis décroissant, puis ordre d'origine.
    // descendingFirst : commencer par le tri décroissant (colonnes numériques)
    Q_INVOKABLE void toggleSort(int column, bool descendingFirst = false);
signals:
    void filterTextChanged();
    void searchRolesChanged();
    void sortChanged();
protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
private:
    // À appeler avant et après la modification des critères de filtre
    void beginRefilter();
    void endRefilter();
    QString m_filterText;
    QString m_normalizedFilter;
    QStringList m_searchRoles;
};

#endif // STUDENTFILTERPROXYMODEL_H
