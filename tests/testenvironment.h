#ifndef TESTENVIRONMENT_H
#define TESTENVIRONMENT_H

#include "datastore.h"
#include "preferences.h"
#include "sqlitedatastore.h"
#include <QApplication>
#include <QDir>
#include <QFileDialog>
#include <QLineEdit>
#include <QSettings>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

namespace test {
    // Dossier propre à l'exécution, supprimé à la fin
    inline QString &rootDir() {
        static QString dir;
        return dir;
    }

    inline QString path(const QString &name) {
        return QDir(rootDir()).filePath(name);
    }

    // Redirige bases et préférences vers un dossier temporaire ; à appeler avant tout autre code
    inline void isolate(const QString &dir) {
        rootDir() = dir;
#if defined(Q_OS_LINUX)
        qputenv("XDG_DATA_HOME", QFile::encodeName(dir + "/data"));
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(dir + "/config"));
#else
        QStandardPaths::setTestModeEnabled(true);
#endif
        QCoreApplication::setOrganizationName("EnhanceTechTests");
        QCoreApplication::setApplicationName("GestionAbsencesTests");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir + "/config");

        // Garde-fou : ne jamais toucher aux données de l'utilisateur
        const QString data {QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)};
        const bool temporary {data.startsWith(dir) || data.contains("qttest")};
        if (!temporary || !data.contains("GestionAbsencesTests") || !QSettings().fileName().startsWith(dir))
            qFatal("Test refusé : le dossier de données n'est pas celui des tests (%s)", qPrintable(data));
        QDir(data).removeRecursively();
    }

    // Première valeur d'une requête sur la base ouverte
    inline QVariant scalar(const QString &sql) {
        QSqlQuery query;
        if (!query.exec(sql))
            qWarning() << sql << query.lastError().text();
        return query.next() ? query.value(0) : QVariant{};
    }

    inline bool exec(const QString &sql) {
        QSqlQuery query;
        const bool ok {query.exec(sql)};
        if (!ok)
            qWarning() << sql << query.lastError().text();
        return ok;
    }

    // Base vide et préférences par défaut
    inline bool freshDatabase(const QString &name = "test.db") {
        auto &connection {dal::dataStore().connection()};
        connection.close();
        const QString file {path(name)};
        if (QFile::exists(file) && !connection.drop(file))
            return false;
        QSettings().clear();
        Preferences::instance().save({});
        return connection.create(file);
    }

    // Répond à la prochaine boîte de sélection de fichier (chemin vide : annuler)
    inline void answerFileDialog(const QString &file) {
        auto *timer {new QTimer(qApp)};
        QObject::connect(timer, &QTimer::timeout, timer, [timer, file]() {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog {qobject_cast<QFileDialog *>(widget)};
                if (!dialog || !dialog->isVisible())
                    continue;
                timer->stop();
                timer->deleteLater();
                if (!file.isEmpty())
                    dialog->findChild<QLineEdit *>("fileNameEdit")->setText(QDir::toNativeSeparators(file));
                // done() est publique dans QDialog : évite la confirmation de remplacement
                static_cast<QDialog *>(dialog)->done(file.isEmpty() ? QDialog::Rejected : QDialog::Accepted);
                return;
            }
        });
        timer->start(50);
    }

    inline bool write(const QString &file, const QByteArray &content) {
        QFile f(file);
        return f.open(QIODevice::WriteOnly) && f.write(content) == content.size();
    }

    inline QByteArray read(const QString &file) {
        QFile f(file);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray{};
    }
}

#define ABSENCES_TEST_MAIN(TestClass) \
    int main(int argc, char *argv[]) { \
        QTemporaryDir dir; \
        if (!dir.isValid()) \
            qFatal("Dossier temporaire indisponible"); \
        test::isolate(dir.path()); \
        QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs); \
        QApplication app(argc, argv); \
        dal::setDataStore(std::make_unique<SqliteDataStore>()); \
        int result; \
        { \
            TestClass object; \
            result = QTest::qExec(&object, argc, argv); \
        } \
        dal::dataStore().connection().close(); \
        return result; \
    }

#endif // TESTENVIRONMENT_H
