#ifndef ABSENCEDATABASEMANAGER_H
#define ABSENCEDATABASEMANAGER_H

#include <QObject>
#include <QQmlEngine>
#include <QProperty>

class AbsenceDatabaseManager : public QObject
{
    Q_OBJECT
    // Année universitaire de la base ouverte
    Q_PROPERTY(QVariantList educationYear READ getEducationYear NOTIFY educationYearChanged)
    // Année universitaire en cours (base proposée quand aucune n'est ouverte)
    Q_PROPERTY(QVariantList currentEducationYear READ getCurrentEducationYear CONSTANT)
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
    QVariantList getCurrentEducationYear() const;
signals:
    void askUserToCreateDatabase();
    void databaseReady();
    void databaseClosed();
    void errorOccurred(const QString &message);
    void educationYearChanged();
private:
    using Years = QPair<int,int>;
    bool databaseExists(const QString &name) const;
    // Année universitaire en cours et nom de sa base
    static Years currentYear();
    static QString defaultName(const Years &years);
    // Ouvre (ou crée) la base name ; l'état n'est modifié qu'en cas de succès.
    // En cas d'échec, la base précédente est rouverte et l'erreur est signalée
    bool switchTo(const QString &name, const Years &years, bool create);
    Years m_educationYear {currentYear()};
    Q_OBJECT_BINDABLE_PROPERTY(AbsenceDatabaseManager,QVariantList, educationYear, &AbsenceDatabaseManager::educationYearChanged)
};

#endif // ABSENCEDATABASEMANAGER_H

