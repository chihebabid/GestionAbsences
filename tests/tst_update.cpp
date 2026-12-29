#include "testenvironment.h"
#include "updatechecker.h"
#include <QTcpServer>
#include <QTcpSocket>

// Recherche de mise à jour auprès d'un serveur local : aucun accès à Internet
class TestUpdate : public QObject {
    Q_OBJECT
private slots:
    void check_data() {
        QTest::addColumn<QByteArray>("status");
        QTest::addColumn<QByteArray>("body");
        QTest::addColumn<bool>("available");
        QTest::addColumn<QString>("message");
        const QByteArray ok {"200 OK"};
        QTest::newRow("même version") << ok << QByteArray(R"({"version":"1.9.0"})") << false << "dernière version";
        QTest::newRow("écriture courte") << ok << QByteArray(R"({"version":"1.9"})") << false << "dernière version";
        QTest::newRow("plus ancienne") << ok << QByteArray(R"({"version":"1.8.5"})") << false << "dernière version";
        // 10 > 9 : comparaison numérique, non alphabétique
        QTest::newRow("plus récente") << ok << QByteArray(R"({"version":"1.10.0"})") << true << "1.10.0 est disponible";
        QTest::newRow("sans version") << ok << QByteArray("{}") << false << "illisible";
        QTest::newRow("pas du JSON") << ok << QByteArray("<html></html>") << false << "illisible";
        QTest::newRow("erreur du site") << QByteArray("404 Not Found") << QByteArray("{}") << false << "indisponible";
    }
    void check() {
        QFETCH(const QByteArray, status);
        QFETCH(const QByteArray, body);
        QFETCH(const bool, available);
        QFETCH(const QString, message);
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server, &QTcpServer::newConnection, &server, [&]() {
            QTcpSocket *socket {server.nextPendingConnection()};
            connect(socket, &QTcpSocket::readyRead, socket, [=]() {
                if (!socket->readAll().contains("\r\n\r\n"))
                    return;
                socket->write("HTTP/1.1 " + status + "\r\nContent-Length: " + QByteArray::number(body.size())
                              + "\r\nConnection: close\r\n\r\n" + body);
                socket->disconnectFromHost();
            });
        });

        UpdateChecker checker("1.9.0");
        checker.setSource(QUrl(QString("http://127.0.0.1:%1/").arg(server.serverPort())));
        checker.check();
        QVERIFY(checker.checking());
        QTRY_VERIFY(!checker.checking());
        QCOMPARE(checker.updateAvailable(), available);
        QVERIFY2(checker.message().contains(message), qPrintable(checker.message()));
        checker.reset();
        QVERIFY(checker.message().isEmpty() && !checker.updateAvailable());
    }

    void unreachable() {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        const quint16 port {server.serverPort()};
        server.close();
        UpdateChecker checker("1.0.0");
        checker.setSource(QUrl(QString("http://127.0.0.1:%1/").arg(port)));
        checker.check();
        QTRY_VERIFY(!checker.checking());
        QVERIFY(!checker.updateAvailable());
        QVERIFY2(checker.message().contains("connexion Internet"), qPrintable(checker.message()));
    }
};

ABSENCES_TEST_MAIN(TestUpdate)
#include "tst_update.moc"
