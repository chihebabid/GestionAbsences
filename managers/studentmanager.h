#ifndef STUDENTMANAGER_H
#define STUDENTMANAGER_H

#include "studentmodel.h"
#include <QObject>
#include <QUrl>
#include <QVariantMap>

class StudentManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(StudentModel* mModel READ mModel CONSTANT)
public:
    explicit StudentManager(QObject *parent = nullptr);
    Q_INVOKABLE void fetchForSection(const int id_section);
    StudentModel* mModel() const {
        return m_model;
    }
    Q_INVOKABLE void deleteSelected();
    // Lecture d'un fichier CSV sans rien enregistrer :
    // {error, rows : [{line, inscri, nom, prenom, mail, error}], valid : nombre de lignes importables}
    Q_INVOKABLE QVariantMap previewCsv(const QUrl &url);
    // Enregistre les lignes valides du dernier aperçu dans la section
    Q_INVOKABLE bool importPreview(const int sectionId);
    Q_INVOKABLE bool addStudent(const int sectionId, const QString &inscri, const QString &nom,
                                const QString &prenom, const QString &mail);
    Q_INVOKABLE void updateStudent(int studentId, int column, const QVariant& value);
    // Champs d'une ligne CSV : séparateur entre guillemets conservé, "" pour un guillemet
    static QStringList parseCsvLine(const QString &line, QChar separator);
signals:
    void sError(const QString &error);
    void sDeleted();
private:
    StudentModel *m_model;
    QList<StudentRecord> m_pending;
};

#endif // STUDENTMANAGER_H
