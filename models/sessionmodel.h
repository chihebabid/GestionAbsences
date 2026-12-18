#ifndef SESSIONMODEL_H
#define SESSIONMODEL_H
#include "entities.h"
#include <QAbstractListModel>
#include <QObject>
#include <QList>
#include <QQmlEngine>

class SessionModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    enum Roles {
        ValueRole = Qt::UserRole + 1
    };
    // Afficher aussi les séances passées (pour saisir ou corriger les présences)
    Q_PROPERTY(bool includePast READ includePast WRITE setIncludePast NOTIFY includePastChanged)
public:
    explicit SessionModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;
    Q_INVOKABLE int getId(const int index) const;
    Q_INVOKABLE const Session& getSelectedSession() const;
    Q_INVOKABLE void setSelectedIndex(const int index);
    Q_INVOKABLE bool removeSession(const int index);
    // Filtrer par section, semestre et module (-1 : pas de filtre), puis recharger
    Q_INVOKABLE void setFilter(const int sectionId, const int semestre, const int moduleId);
    // Liste vide jusqu'au prochain setFilter (ex. aucune section sélectionnée)
    Q_INVOKABLE void clear();
    // Indice de la séance d'identifiant id, -1 si elle n'est pas affichée
    Q_INVOKABLE int indexOfId(const int id) const;
    // Date (dd/MM/yyyy), heure de début et durée (minutes) de la séance affichée à index
    Q_INVOKABLE QVariantMap sessionInfo(const int index) const;
    Q_INVOKABLE bool rescheduleSession(const int index, const QString &date, const QString &startTime, const int duration);
    bool includePast() const;
    void setIncludePast(const bool include);

public slots:
    void loadSessions();
signals:
    void includePastChanged();
private:
    QList<Session> m_data;
    int m_current_index {-1};
    bool m_include_past {false};
    SessionFilter m_filter;
    // Vrai après clear() : un filtre à -1 signifierait « toutes les séances »
    bool m_cleared {false};

};

#endif // SESSIONMODEL_H


