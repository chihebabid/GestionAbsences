#include "updatechecker.h"
#include <QDebug>
#include <QDesktopServices>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QVersionNumber>

namespace {
    constexpr auto c_source {"https://www.enhancetech.tn/api/version.php?produit=gestion-absences"};
    constexpr auto c_downloadPage {"https://www.enhancetech.tn/gestion-absences.html#telechargement"};
    constexpr int c_timeoutMs {15000};
}

UpdateChecker::UpdateChecker(const QString &currentVersion, QObject *parent)
    : QObject{parent}, m_currentVersion{currentVersion}, m_source{QString(c_source)} {
}

void UpdateChecker::check() {
    if (m_checking)
        return;
    m_checking = true;
    m_updateAvailable = false;
    m_message = "Recherche en cours…";
    emit changed();

    QNetworkRequest request(m_source);
    request.setHeader(QNetworkRequest::UserAgentHeader, "GestionAbsences");
    request.setTransferTimeout(c_timeoutMs);
    QNetworkReply *reply {m_network.get(request)};
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            qWarning() << "Recherche de mise à jour :" << reply->errorString();
            // Le serveur a répondu, mais par une erreur : la connexion n'est pas en cause
            const bool answered {reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).isValid()};
            finish(answered ? "Le service de mise à jour est indisponible. Réessayez plus tard."
                            : "Impossible de joindre www.enhancetech.tn. Vérifiez votre connexion Internet.");
            return;
        }
        const QString text {QJsonDocument::fromJson(reply->readAll()).object().value("version").toString()};
        const QVersionNumber latest {QVersionNumber::fromString(text)};
        if (latest.isNull()) {
            finish("La réponse du site est illisible. Réessayez plus tard.");
            return;
        }
        // normalized() : 1.0 et 1.0.0 sont la même version
        if (latest.normalized() > QVersionNumber::fromString(m_currentVersion).normalized())
            finish(QString("La version %1 est disponible (version installée : %2).").arg(latest.toString(), m_currentVersion), true);
        else
            finish(QString("Vous utilisez la dernière version (%1).").arg(m_currentVersion));
    });
}

void UpdateChecker::reset() {
    if (!m_checking)
        finish({});
}

void UpdateChecker::openDownloadPage() const {
    QDesktopServices::openUrl(QUrl(QString(c_downloadPage)));
}

void UpdateChecker::finish(const QString &message, bool updateAvailable) {
    m_checking = false;
    m_updateAvailable = updateAvailable;
    m_message = message;
    emit changed();
}
