#ifndef STUDENTMODEL_H
#define STUDENTMODEL_H
#include "globals.h"
#include "basemodel.h"

struct Student : public base_struct_t {
    int id;
    QString inscri;
    QString name;
    QString firstName;
    QString mail;
    bool selected {false};
    int sectionId;
};

class StudentModel : public BaseModel {
    Q_OBJECT
    QML_ELEMENT
public:
    enum Roles { InscriRole = Qt::UserRole + 1,NomRole, PrenomRole,MailRole,SelectRole};
    explicit StudentModel(QObject *parent = nullptr);
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    QHash<int, QByteArray> roleNames() const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    Q_INVOKABLE void clearSelection();
    bool removeRow(int row);
    bool updateStudentData(int studentId, int role, const QVariant& value);
    Q_INVOKABLE int getStudentId(int row) const;
    bool isSelected(int row) const;
};

#endif // STUDENTMODEL_H
