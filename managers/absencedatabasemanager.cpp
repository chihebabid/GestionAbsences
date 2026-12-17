#include "absencedatabasemanager.h"
#include "datastore.h"
#include <QDate>
#include <QDebug>
#include <QFileDialog>
#include <QRegularExpression>
#include "misc.h"

AbsenceDatabaseManager::AbsenceDatabaseManager(QObject *parent)
    : QObject(parent) {}

bool AbsenceDatabaseManager::databaseExists() const {
    auto &connection {dal::dataStore().connection()};
    return connection.exists(am::dbInfo.dbName) && connection.open(am::dbInfo.dbName);
}

void AbsenceDatabaseManager::openDatabase() {
    const QString suffix {dal::dataStore().connection().nameSuffix()};
    // Proposer le dossier de la base courante
    const QString dir {QFileInfo(am::dbInfo.dbName).absolutePath()};
    QString filePath = QFileDialog::getOpenFileName(nullptr, "Ouvrir une BD", dir, QString("Fichiers DB (abs_????_????%1)").arg(suffix));
    if (filePath.isNull()) {
        return;
    }
    am::dbInfo.dbName=filePath;
    QFileInfo pathInfo(filePath);
    QString fileName = pathInfo.fileName();
    QStringList list {fileName.split("_")};
    if (list.size() < 3) {
        qWarning() << "Nom de fichier de base de données invalide :" << fileName;
        return;
    }
    list[2].chop(suffix.size());
    m_educationYear={list[1].toInt(),list[2].toInt()};
    qDebug()<<"Academic year: "<<list[1].toInt()<<" "<<list[2].toInt();
    emit educationYearChanged();
    // Fermer la base courante : les pages seront rechargées pour la nouvelle base
    if (dal::dataStore().connection().isOpen()) {
        closeDatabase();
    }
    if (databaseExists()) {
        emit databaseReady();
    }
}
void AbsenceDatabaseManager::openCurrentYearDatabase() {
    init();
    if (databaseExists()) {
        emit databaseReady();
    } else {
        createDatabase();
    }
}

void AbsenceDatabaseManager::reportError(const QString &message) {
    emit errorOccurred(message);
}

void AbsenceDatabaseManager::closeDatabase() {
    dal::dataStore().connection().close();
    emit databaseClosed();
}

/*
 * Déterminer l'année universitaire courante
 */
void AbsenceDatabaseManager::init() {
    QDate currentDate = QDate::currentDate();
    auto month {currentDate.month()};
    int year {currentDate.year()};
    m_educationYear=month<=8 ? QPair<int,int>{year - 1,year} : QPair<int,int>{year,year+1};
    emit educationYearChanged();
    am::dbInfo.dbName = dal::dataStore().connection().defaultName(QString("abs_%1_%2")
                            .arg(m_educationYear.first)
                            .arg(m_educationYear.second));
    qDebug()<<"DB Name: "<<am::dbInfo.dbName;
}
void AbsenceDatabaseManager::initialize() {
    init();
    if (!databaseExists()) {
        qDebug()<<"DB doesn't exist";
        emit askUserToCreateDatabase();
    } else {
        qDebug()<<"DB already exist";
        emit databaseReady();
    }
}

void AbsenceDatabaseManager::createDatabase() {
    if (!dal::dataStore().connection().create(am::dbInfo.dbName)) {
        emit errorOccurred("Impossible de créer la base " + am::dbInfo.dbName);
        return;
    }
    emit databaseReady();
}


QVariantList AbsenceDatabaseManager::getEducationYear() const {
    return QVariantList{m_educationYear.first,m_educationYear.second};
}



