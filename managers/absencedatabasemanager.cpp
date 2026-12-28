#include "absencedatabasemanager.h"
#include "icalendar.h"
#include "datastore.h"
#include <QSaveFile>
#include <QDate>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include "misc.h"
#include <algorithm>

AbsenceDatabaseManager::AbsenceDatabaseManager(QObject *parent)
    : QObject(parent) {}

bool AbsenceDatabaseManager::databaseExists(const QString &name) const {
    // Simple test d'existence du fichier, sans l'ouvrir
    return dal::dataStore().connection().exists(name);
}

AbsenceDatabaseManager::Years AbsenceDatabaseManager::currentYear() {
    // L'année universitaire commence en septembre
    const QDate currentDate {QDate::currentDate()};
    const int year {currentDate.year()};
    return currentDate.month() <= 8 ? Years{year - 1, year} : Years{year, year + 1};
}

QString AbsenceDatabaseManager::defaultName(const Years &years) {
    return dal::dataStore().connection().defaultName(QString("abs_%1_%2").arg(years.first).arg(years.second));
}

// Années d'un nom de fichier abs_AAAA_AAAA<suffixe>, ou d'une sauvegarde datée
// (abs_AAAA_AAAA_sauvegarde_<date><suffixe>) ; faux si le nom ne respecte pas ce format
static bool yearsFromFileName(const QString &fileName, const QString &suffix, QPair<int,int> &years) {
    static const QRegularExpression format {"^abs_(\\d{4})_(\\d{4})(_sauvegarde_[\\d-]+)?$"};
    if (!fileName.endsWith(suffix))
        return false;
    const auto match {format.match(fileName.chopped(suffix.size()))};
    if (!match.hasMatch())
        return false;
    years = {match.captured(1).toInt(), match.captured(2).toInt()};
    return years.second == years.first + 1;
}

bool AbsenceDatabaseManager::switchTo(const QString &name, const Years &years, bool create,
                                      const std::function<bool()> &fill) {
    auto &connection {dal::dataStore().connection()};
    const bool wasOpen {connection.isOpen()};
    const QString previous {am::dbInfo.dbName};

    // open() et create() ferment la base courante
    bool ok {create ? connection.create(name) : connection.open(name)};
    if (ok && fill && !dal::dataStore().transaction(fill)) {
        // Ne pas laisser une base incomplète, qui serait ouverte ensuite comme base de l'année
        connection.close();
        connection.drop(name);
        ok = false;
    }
    if (!ok) {
        if (wasOpen && !connection.open(previous)) {
            // Base précédente inaccessible : les pages doivent l'oublier
            emit databaseClosed();
        }
        emit errorOccurred(create ? "Impossible de créer la base :\n" + name
                                  : "Impossible d'ouvrir la base :\n" + name
                                    + "\n\nLe fichier est illisible, n'est pas une base de données "
                                      "ou n'a pas pu être mis à jour vers la version actuelle.");
        return false;
    }
    // Les pages de l'ancienne base sont fermées puis rechargées pour la nouvelle
    if (wasOpen)
        emit databaseClosed();
    am::dbInfo.dbName = name;
    if (years != m_educationYear) {
        m_educationYear = years;
        emit educationYearChanged();
    }
    qDebug() << "DB Name: " << name;
    remember(name);
    emit recentDatabasesChanged();
    emit databaseReady();
    return true;
}

void AbsenceDatabaseManager::openDatabase() {
    const QString suffix {dal::dataStore().connection().nameSuffix()};
    // Proposer le dossier de la base courante (ou celui des bases par défaut)
    const QString current {am::dbInfo.dbName.isEmpty() ? defaultName(currentYear()) : am::dbInfo.dbName};
    const QString dir {QFileInfo(current).absolutePath()};
    QString filePath = QFileDialog::getOpenFileName(nullptr, "Ouvrir une BD", dir, QString("Fichiers DB (abs_????_????%1 abs_????_????_sauvegarde_*%1)").arg(suffix));
    if (filePath.isNull()) {
        return;
    }
    openFile(filePath);
}

void AbsenceDatabaseManager::openFile(const QString &filePath) {
    const QString suffix {dal::dataStore().connection().nameSuffix()};
    // L'année universitaire est déduite du nom du fichier
    const QString fileName {QFileInfo(filePath).fileName()};
    Years years;
    if (!yearsFromFileName(fileName, suffix, years)) {
        qWarning() << "Nom de fichier de base de données invalide :" << fileName;
        emit errorOccurred(QString("Nom de fichier invalide : « %1 ».\n\n"
                                   "Le nom doit être de la forme abs_AAAA_AAAA%2 (ex. abs_2026_2027%2), "
                                   "les deux années se suivant.").arg(fileName, suffix));
        return;
    }
    switchTo(filePath, years, false);
}

void AbsenceDatabaseManager::openRecentDatabase(const QString &path) {
    if (!databaseExists(path)) {
        emit recentDatabasesChanged();
        emit errorOccurred("Base introuvable :\n" + path);
        return;
    }
    openFile(path);
}

void AbsenceDatabaseManager::remember(const QString &path) {
    constexpr int maxRecent {6};
    QSettings settings;
    QStringList recent {settings.value("recentDatabases").toStringList()};
    const QString absolute {QFileInfo(path).absoluteFilePath()};
    recent.removeAll(absolute);
    recent.prepend(absolute);
    settings.setValue("recentDatabases", QStringList{recent.mid(0, maxRecent)});
}

QVariantList AbsenceDatabaseManager::recentDatabases() const {
    QVariantList list;
    for (const QString &path : QSettings().value("recentDatabases").toStringList()) {
        const QFileInfo info {path};
        if (databaseExists(path))
            list << QVariantMap{{"path", path}, {"name", info.fileName()}, {"folder", info.absolutePath()}};
    }
    return list;
}

void AbsenceDatabaseManager::backupDatabase() {
    auto &connection {dal::dataStore().connection()};
    if (!connection.isOpen()) {
        emit errorOccurred("Aucune base ouverte à sauvegarder.");
        return;
    }
    const QString suffix {connection.nameSuffix()};
    const QString name {QString("abs_%1_%2_sauvegarde_%3%4").arg(m_educationYear.first).arg(m_educationYear.second)
                            .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd-HHmmss"), suffix)};
    QString filePath = QFileDialog::getSaveFileName(nullptr, "Sauvegarder la base", QDir::home().filePath(name),
                                                    QString("Fichiers DB (*%1)").arg(suffix));
    if (filePath.isEmpty())
        return;
    if (!filePath.endsWith(suffix, Qt::CaseInsensitive))
        filePath += suffix;
    if (connection.backup(filePath))
        emit infoOccurred("Sauvegarde", "Base sauvegardée dans :\n" + filePath);
    else
        emit errorOccurred("La sauvegarde a échoué :\n" + filePath
                           + "\n\nChoisissez un autre emplacement que la base ouverte.");
}

void AbsenceDatabaseManager::exportCalendar(int sectionId, const QString &sectionName) {
    SessionFilter filter;
    filter.sectionId = sectionId;
    const auto count {dal::dataStore().sessions().find(filter).size()};
    if (count == 0) {
        emit errorOccurred("Aucune séance à exporter.");
        return;
    }
    QString name {QString("Seances_%1_%2").arg(m_educationYear.first).arg(m_educationYear.second)};
    if (sectionId >= 0)
        name += "_" + QString(sectionName).replace(QRegularExpression("[^\\w-]+", QRegularExpression::UseUnicodePropertiesOption), "_");
    QString filePath = QFileDialog::getSaveFileName(nullptr, "Exporter le calendrier", QDir::home().filePath(name + ".ics"),
                                                    "Fichiers iCalendar (*.ics)");
    if (filePath.isEmpty())
        return;
    if (!filePath.endsWith(".ics", Qt::CaseInsensitive))
        filePath += ".ics";
    if (writeCalendar(filePath, sectionId))
        emit infoOccurred("Calendrier exporté", QString("%1 séance(s) exportée(s) dans :\n%2").arg(count).arg(filePath)
                          + "\n\nImportez ce fichier dans votre agenda, de préférence dans un agenda réservé aux séances.");
    else
        emit errorOccurred("Impossible d'écrire le fichier :\n" + filePath);
}

bool AbsenceDatabaseManager::writeCalendar(const QString &filePath, int sectionId) const {
    SessionFilter filter;
    filter.sectionId = sectionId;
    QSaveFile file(filePath);
    return file.open(QIODevice::WriteOnly)
           && file.write(am::toICalendar(dal::dataStore().sessions().find(filter), m_educationYear.first)) > 0
           && file.commit();
}

QString AbsenceDatabaseManager::structureSource(int startYear) {
    const auto &connection {dal::dataStore().connection()};
    if (connection.isOpen())
        return am::dbInfo.dbName;
    const QString previous {defaultName({startYear - 1, startYear})};
    return connection.exists(previous) ? previous : QString{};
}

QVariantMap AbsenceDatabaseManager::newYearInfo(int startYear) const {
    auto &store {dal::dataStore()};
    int sections {-1}, modules {-1};
    if (store.connection().isOpen()) {
        const auto all {store.sections().findAll()};
        sections = all.size();
        modules = 0;
        for (const Section &s : all)
            for (const int semestre : {1, 2})
                modules += store.modules().findBySection(s.id, semestre).size();
    }
    const QString source {structureSource(startYear)};
    return {{"exists", databaseExists(defaultName({startYear, startYear + 1}))},
            {"source", source.isEmpty() ? source : QFileInfo(source).fileName()},
            {"sections", sections}, {"modules", modules}};
}

bool AbsenceDatabaseManager::createNewYear(int startYear, bool copySections, bool copyModules) {
    auto &store {dal::dataStore()};
    const Years years {startYear, startYear + 1};
    const QString name {defaultName(years)};
    if (databaseExists(name)) {
        emit errorOccurred(QString("La base de l'année %1 - %2 existe déjà.").arg(years.first).arg(years.second));
        return false;
    }

    // Structure lue avant la création, qui ferme la base source
    struct ModuleCopy { QString nom; int semestre; };
    QList<QPair<QString, QList<ModuleCopy>>> structure;
    const QString source {structureSource(startYear)};
    if (copySections && !source.isEmpty()) {
        const bool wasOpen {store.connection().isOpen()};
        if (!wasOpen && !store.connection().open(source)) {
            emit errorOccurred("Impossible de lire la structure de la base :\n" + source);
            return false;
        }
        for (const Section &s : store.sections().findAll()) {
            QList<ModuleCopy> modules;
            if (copyModules) {
                for (const int semestre : {1, 2})
                    for (const Module &m : store.modules().findBySection(s.id, semestre))
                        modules.append({m.nom, semestre});
            }
            structure.append({s.nom, modules});
        }
        const bool readOk {store.lastError().isEmpty()};
        if (!wasOpen)
            store.connection().close();
        if (!readOk) {
            emit errorOccurred("Impossible de lire la structure de la base :\n" + source);
            return false;
        }
    }

    return switchTo(name, years, true, [&]() {
        for (const auto &[nom, modules] : structure) {
            if (!store.sections().insert(nom))
                return false;
            const auto sections {store.sections().findAll()};
            const auto section {std::find_if(sections.cbegin(), sections.cend(), [&nom = nom](const Section &s) { return s.nom == nom; })};
            if (section == sections.cend())
                return false;
            for (const ModuleCopy &m : modules)
                if (!store.modules().addToSection(m.nom, section->id, years.first, m.semestre))
                    return false;
        }
        return true;
    });
}

void AbsenceDatabaseManager::openCurrentYearDatabase() {
    const Years years {currentYear()};
    const QString name {defaultName(years)};
    switchTo(name, years, !databaseExists(name));
}

void AbsenceDatabaseManager::reportError(const QString &message) {
    emit errorOccurred(message);
}

void AbsenceDatabaseManager::closeDatabase() {
    dal::dataStore().connection().close();
    emit databaseClosed();
}

bool AbsenceDatabaseManager::isOpen() const {
    return dal::dataStore().connection().isOpen();
}

void AbsenceDatabaseManager::initialize() {
    // Au démarrage : base de l'année en cours, création proposée si elle n'existe pas
    const Years years {currentYear()};
    const QString name {defaultName(years)};
    if (!databaseExists(name)) {
        qDebug()<<"DB doesn't exist";
        emit askUserToCreateDatabase();
    } else {
        qDebug()<<"DB already exist";
        switchTo(name, years, false);
    }
}

void AbsenceDatabaseManager::createDatabase() {
    // Base de l'année en cours (proposée au démarrage ou depuis l'écran sans base)
    const Years years {currentYear()};
    switchTo(defaultName(years), years, true);
}


QVariantList AbsenceDatabaseManager::getEducationYear() const {
    return QVariantList{m_educationYear.first,m_educationYear.second};
}

QVariantList AbsenceDatabaseManager::getCurrentEducationYear() const {
    const Years years {currentYear()};
    return QVariantList{years.first, years.second};
}



