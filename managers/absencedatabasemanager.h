#ifndef ABSENCEDATABASEMANAGER_H
#define ABSENCEDATABASEMANAGER_H

#include <QObject>
#include <QQmlEngine>
#include <QProperty>

class AbsenceDatabaseManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList educationYear READ getEducationYear NOTIFY educationYearChanged)
public:
    explicit AbsenceDatabaseManager(QObject *parent = nullptr);
    Q_INVOKABLE void createDatabase();
    void initialize();
    Q_INVOKABLE void openDatabase();
    Q_INVOKABLE void closeDatabase();
    // Ouvrir la base de l'année universitaire courante, en la créant si nécessaire
    Q_INVOKABLE void openCurrentYearDatabase();
    // Afficher un message d'erreur à l'utilisateur (signal errorOccurred)
    Q_INVOKABLE void reportError(const QString &message);
    QVariantList getEducationYear() const;
signals:
    void askUserToCreateDatabase();
    void databaseReady();
    void databaseClosed();
    void errorOccurred(const QString &message);
    void educationYearChanged();
private:
    bool databaseExists() const;
    void createSchema();
    void init();
    QPair<int,int> m_educationYear;
    Q_OBJECT_BINDABLE_PROPERTY(AbsenceDatabaseManager,QVariantList, educationYear, &AbsenceDatabaseManager::educationYearChanged)
};

#endif // ABSENCEDATABASEMANAGER_H

