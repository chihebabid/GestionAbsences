#include "absencedatabasemanager.h"
#include "datastore.h"
#include <QDate>
#include <QDebug>
#include <QFileDialog>
#include <QRegularExpression>
#include "misc.h"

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

// Années d'un nom de fichier abs_AAAA_AAAA<suffixe> ; faux si le nom ne respecte pas ce format
static bool yearsFromFileName(const QString &fileName, const QString &suffix, QPair<int,int> &years) {
    static const QRegularExpression format {"^abs_(\\d{4})_(\\d{4})$"};
    if (!fileName.endsWith(suffix))
        return false;
    const auto match {format.match(fileName.chopped(suffix.size()))};
    if (!match.hasMatch())
        return false;
    years = {match.captured(1).toInt(), match.captured(2).toInt()};
    return years.second == years.first + 1;
}

bool AbsenceDatabaseManager::switchTo(const QString &name, const Years &years, bool create) {
    auto &connection {dal::dataStore().connection()};
    const bool wasOpen {connection.isOpen()};
    const QString previous {am::dbInfo.dbName};

    // open() et create() ferment la base courante
    if (!(create ? connection.create(name) : connection.open(name))) {
        if (wasOpen && !connection.open(previous)) {
            // Base précédente inaccessible : les pages doivent l'oublier
            emit databaseClosed();
        }
        emit errorOccurred(create ? "Impossible de créer la base :\n" + name
                                  : "Impossible d'ouvrir la base :\n" + name
                                    + "\n\nLe fichier est illisible ou n'est pas une base de données.");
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
    emit databaseReady();
    return true;
}

void AbsenceDatabaseManager::openDatabase() {
    const QString suffix {dal::dataStore().connection().nameSuffix()};
    // Proposer le dossier de la base courante (ou celui des bases par défaut)
    const QString current {am::dbInfo.dbName.isEmpty() ? defaultName(currentYear()) : am::dbInfo.dbName};
    const QString dir {QFileInfo(current).absolutePath()};
    QString filePath = QFileDialog::getOpenFileName(nullptr, "Ouvrir une BD", dir, QString("Fichiers DB (abs_????_????%1)").arg(suffix));
    if (filePath.isNull()) {
        return;
    }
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



