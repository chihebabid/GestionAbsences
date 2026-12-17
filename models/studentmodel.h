#ifndef STUDENTMODEL_H
#define STUDENTMODEL_H
#include "entities.h"
#include <QAbstractTableModel>
#include <QQmlEngine>

class StudentModel : public QAbstractTableModel {
    Q_OBJECT
    QML_ELEMENT
    // Nombre d'éléments sélectionnés (active le bouton Supprimer)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectedCountChanged)
public:
    enum Roles { InscriRole = Qt::UserRole + 1,NomRole, PrenomRole,MailRole,SelectRole};
    static constexpr int c_columncount {4};
    explicit StudentModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    QHash<int, QByteArray> roleNames() const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    // Remplacer la liste des étudiants affichés
    void setStudents(const QList<StudentRecord> &students);
    Q_INVOKABLE void clearSelection();
    bool removeRow(int row);
    bool updateStudentData(int studentId, int role, const QVariant& value);
    Q_INVOKABLE int getStudentId(int row) const;
    bool isSelected(int row) const;
    int selectedCount() const;
signals:
    void selectedCountChanged();
private:
    QList<StudentRecord> m_data;
};

#endif // STUDENTMODEL_H
