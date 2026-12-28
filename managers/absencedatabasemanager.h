#ifndef ABSENCEDATABASEMANAGER_H
#define ABSENCEDATABASEMANAGER_H

#include <QObject>
#include <QQmlEngine>
#include <QProperty>
#include <functional>

class AbsenceDatabaseManager : public QObject
{
    Q_OBJECT
    // Année universitaire de la base ouverte
    Q_PROPERTY(QVariantList educationYear READ getEducationYear NOTIFY educationYearChanged)
    // Année universitaire en cours (base proposée quand aucune n'est ouverte)
    Q_PROPERTY(QVariantList currentEducationYear READ getCurrentEducationYear CONSTANT)
    // Bases récemment ouvertes et toujours présentes, la plus récente en premier : [{path, name, folder}]
    Q_PROPERTY(QVariantList recentDatabases READ recentDatabases NOTIFY recentDatabasesChanged)
public:
    explicit AbsenceDatabaseManager(QObject *parent = nullptr);
    Q_INVOKABLE void createDatabase();
    void initialize();
    Q_INVOKABLE void openDatabase();
    Q_INVOKABLE void closeDatabase();
    Q_INVOKABLE bool isOpen() const;
    // Ouvrir la base de l'année universitaire courante, en la créant si nécessaire
    Q_INVOKABLE void openCurrentYearDatabase();
    // Ouvrir une base de la liste recentDatabases
    Q_INVOKABLE void openRecentDatabase(const QString &path);
    // Enregistrer une copie datée de la base ouverte, à l'emplacement choisi par l'utilisateur
    Q_INVOKABLE void backupDatabase();
    // Exporte toutes les séances de l'année au format iCalendar (sectionId -1 : toutes les sections)
    Q_INVOKABLE void exportCalendar(int sectionId, const QString &sectionName);
    // Écrit le fichier iCalendar ; renvoie faux en cas d'échec
    bool writeCalendar(const QString &filePath, int sectionId) const;
    // Nouvelle année startYear / startYear + 1 : {exists, source (base à reconduire, vide si aucune),
    // sections, modules (-1 : base source non ouverte)}
    Q_INVOKABLE QVariantMap newYearInfo(int startYear) const;
    // Crée et ouvre la base de l'année, avec les sections (et les modules) de la base source
    Q_INVOKABLE bool createNewYear(int startYear, bool copySections, bool copyModules);
    QVariantList recentDatabases() const;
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
    void recentDatabasesChanged();
    // Message d'information (ex. sauvegarde réussie)
    void infoOccurred(const QString &title, const QString &message);
private:
    using Years = QPair<int,int>;
    bool databaseExists(const QString &name) const;
    // Année universitaire en cours et nom de sa base
    static Years currentYear();
    static QString defaultName(const Years &years);
    // Ouvre (ou crée) la base name ; l'état n'est modifié qu'en cas de succès.
    // En cas d'échec, la base précédente est rouverte et l'erreur est signalée
    // fill : remplit une base créée avant son affichage ; si elle échoue, la base est supprimée
    bool switchTo(const QString &name, const Years &years, bool create, const std::function<bool()> &fill = {});
    // Ouvre le fichier après vérification de son nom
    void openFile(const QString &filePath);
    // Base dont la structure est reconduite : la base ouverte, sinon celle de l'année précédente
    static QString structureSource(int startYear);
    static void remember(const QString &path);
    Years m_educationYear {currentYear()};
    Q_OBJECT_BINDABLE_PROPERTY(AbsenceDatabaseManager,QVariantList, educationYear, &AbsenceDatabaseManager::educationYearChanged)
};

#endif // ABSENCEDATABASEMANAGER_H

