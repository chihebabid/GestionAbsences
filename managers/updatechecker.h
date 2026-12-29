#ifndef UPDATECHECKER_H
#define UPDATECHECKER_H
#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>

/*
 * Recherche d'une nouvelle version sur le site d'EnhanceTech (api/version.php), à la demande de
 * l'utilisateur. Le téléchargement se fait ensuite dans le navigateur, sur la page du produit.
 */
class UpdateChecker : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool checking READ checking NOTIFY changed)
    Q_PROPERTY(bool updateAvailable READ updateAvailable NOTIFY changed)
    // Résultat de la dernière recherche, en clair (vide : aucune recherche)
    Q_PROPERTY(QString message READ message NOTIFY changed)
public:
    // currentVersion : version complète, ex. 1.0.0
    explicit UpdateChecker(const QString &currentVersion, QObject *parent = nullptr);

    bool checking() const { return m_checking; }
    bool updateAvailable() const { return m_updateAvailable; }
    QString message() const { return m_message; }
    // Adresse interrogée, remplacée dans les tests
    void setSource(const QUrl &source) { m_source = source; }

    Q_INVOKABLE void check();
    // Oublie le dernier résultat, sauf pendant une recherche
    Q_INVOKABLE void reset();
    Q_INVOKABLE void openDownloadPage() const;
signals:
    void changed();
private:
    void finish(const QString &message, bool updateAvailable = false);
    QNetworkAccessManager m_network;
    QString m_currentVersion;
    QUrl m_source;
    QString m_message;
    bool m_checking {false};
    bool m_updateAvailable {false};
};

#endif // UPDATECHECKER_H
