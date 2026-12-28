#include "studentmanager.h"
#include "studentmodel.h"
#include "datastore.h"
#include <QFile>
#include <QSet>
#include <QStringDecoder>
#include <QUrl>

StudentManager::StudentManager(QObject *parent)
    : QObject{parent}, m_model{new StudentModel{this}}
{}

QStringList StudentManager::parseCsvLine(const QString &line, QChar separator) {
    QStringList fields;
    QString field;
    bool quoted {false};
    for (int i {}; i < line.size(); ++i) {
        const QChar c {line[i]};
        if (quoted) {
            if (c == '"') {
                // "" : guillemet littéral ; " seul : fin du champ entre guillemets
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    field += '"';
                    ++i;
                } else {
                    quoted = false;
                }
            } else {
                field += c;
            }
        } else if (c == '"') {
            quoted = true;
        } else if (c == separator) {
            fields << field.trimmed();
            field.clear();
        } else {
            field += c;
        }
    }
    fields << field.trimmed();
    return fields;
}


void StudentManager::fetchForSection(const int id_section) {
    auto &store {dal::dataStore()};
    if (!store.connection().isOpen()) {
        qWarning() << "Base de données non ouverte !";
        emit sError(QString{"Base de données non ouverte !"});
        return;
    }
    const auto records {store.students().findBySection(id_section)};
    if (!store.lastError().isEmpty()) {
        emit sError(store.lastError());
        return;
    }
    m_model->setStudents(records);
}

QVariantMap StudentManager::previewCsv(const QUrl &url) {
    m_pending.clear();
    // Une liste d'étudiants est petite : ne pas charger un fichier choisi par erreur
    constexpr qint64 maxSize {10 * 1024 * 1024};
    QFile fichier(url.toLocalFile());
    if (!fichier.open(QIODevice::ReadOnly) || fichier.size() > maxSize)
        return {{"error", "Impossible de lire le fichier " + url.toLocalFile()}};
    const QByteArray contenu {fichier.readAll()};
    // Excel enregistre souvent les CSV avec l'encodage de Windows plutôt qu'en UTF-8
    QStringDecoder utf8(QStringDecoder::Utf8);
    QString texte {utf8(contenu)};
    if (utf8.hasError())
        texte = QString::fromLatin1(contenu);

    // Numéros déjà utilisés, toutes sections confondues
    auto &store {dal::dataStore()};
    QSet<QString> inscrisDeLaBase;
    for (const Section &section : store.sections().findAll()) {
        for (const StudentRecord &e : store.students().findBySection(section.id))
            inscrisDeLaBase.insert(e.inscri);
    }

    bool premiereLigne = true;
    // Séparateur détecté sur l'entête : ";" (Excel en français) ou ","
    QChar separateur {','};
    int numeroLigne {};
    QSet<QString> inscrisDuFichier;
    QVariantList lignes;
    for (const QString &brute : texte.split('\n')) {
        const QString ligne {brute.trimmed()};
        ++numeroLigne;
        if (ligne.isEmpty())
            continue;

        if (premiereLigne) {
            premiereLigne = false; // ignorer l'entête
            separateur = ligne.count(';') > ligne.count(',') ? QChar{';'} : QChar{','};
            continue;
        }

        // Champs vides conservés (ex. e-mail absent)
        const QStringList champs {parseCsvLine(ligne, separateur)};
        // Ligne sans contenu (ex. ";;;" laissé par Excel)
        if (champs.join(QString{}).trimmed().isEmpty())
            continue;

        const StudentRecord e {0, champs.value(0), champs.value(1), champs.value(2), champs.value(3)};
        QString erreur;
        if (champs.size() < 3)
            erreur = "Trois colonnes attendues au moins";
        else if (e.inscri.isEmpty())
            erreur = "Numéro d'inscription manquant";
        else if (e.lastName.isEmpty())
            erreur = "Nom manquant";
        else if (inscrisDuFichier.contains(e.inscri))
            erreur = "Numéro en double dans le fichier";
        else if (inscrisDeLaBase.contains(e.inscri))
            erreur = "Numéro déjà utilisé dans la base";
        if (erreur.isEmpty()) {
            inscrisDuFichier.insert(e.inscri);
            m_pending << e;
        }
        lignes << QVariantMap{{"line", numeroLigne}, {"inscri", e.inscri}, {"nom", e.lastName},
                              {"prenom", e.firstName}, {"mail", e.mail}, {"error", erreur}};
    }
    if (lignes.isEmpty())
        return {{"error", "Aucun étudiant trouvé dans le fichier (colonnes attendues : inscription, nom, prénom, e-mail)."}};
    return {{"error", ""}, {"rows", lignes}, {"valid", m_pending.size()}};
}

bool StudentManager::importPreview(const int sectionId) {
    auto &store {dal::dataStore()};
    // Toutes les lignes valides sont importées, ou aucune en cas d'erreur
    QString inscri;
    const bool ok {sectionId >= 0 && store.transaction([&]() {
        for (const StudentRecord &e : std::as_const(m_pending)) {
            inscri = e.inscri;
            if (!store.students().insert(e, sectionId))
                return false;
        }
        return true;
    })};
    m_pending.clear();
    if (!ok) {
        qWarning() << "Import CSV annulé :" << inscri << store.lastError();
        emit sError("Import annulé, aucun étudiant ajouté.\n\nN° d'inscription " + inscri + " : " + store.lastError());
    }
    fetchForSection(sectionId);
    return ok;
}

bool StudentManager::addStudent(const int sectionId, const QString &inscri, const QString &nom,
                                const QString &prenom, const QString &mail) {
    if (sectionId < 0 || inscri.trimmed().isEmpty() || nom.trimmed().isEmpty()) {
        emit sError("Le numéro d'inscription et le nom sont obligatoires.");
        return false;
    }
    auto &store {dal::dataStore()};
    const StudentRecord e {0, inscri.trimmed(), nom.trimmed(), prenom.trimmed(), mail.trimmed()};
    if (!store.students().insert(e, sectionId)) {
        emit sError("Impossible d'ajouter l'étudiant (numéro d'inscription déjà utilisé ?) : " + store.lastError());
        return false;
    }
    fetchForSection(sectionId);
    return true;
}

void StudentManager::deleteSelected() {
    auto &store {dal::dataStore()};
    StudentModel* model = mModel();
    bool deleted {false};
    // Parcours en ordre inverse pour conserver la validité des indices
    for (int row {model->rowCount() - 1}; row >= 0; --row) {
        if (!model->isSelected(row))
            continue;
        if (!store.students().remove(model->getStudentId(row))) {
            emit sError(store.lastError());
            continue;
        }
        model->removeRow(row);
        deleted = true;
    }
    if (deleted) {
        emit sDeleted();
    }
}

void StudentManager::updateStudent(int studentId, int column, const QVariant& value) {
    StudentField field;
    StudentModel::Roles role;
    switch (column) {
    case 0 :
        field = StudentField::Inscri;
        role=StudentModel::InscriRole;
        break;
    case 1 :
        field = StudentField::LastName;
        role=StudentModel::NomRole;
        break;
    case 2:
        field = StudentField::FirstName;
        role=StudentModel::PrenomRole;
        break;
    case 3:
        field = StudentField::Mail;
        role=StudentModel::MailRole;
        break;
    default:
        qWarning() << "Colonne non supportée pour update DB:" << column;
        return;
    }
    // Mêmes règles que addStudent()
    const QString text {value.toString().trimmed()};
    if (text.isEmpty() && (field == StudentField::Inscri || field == StudentField::LastName)) {
        emit sError("Le numéro d'inscription et le nom sont obligatoires.");
        return;
    }
    auto &store {dal::dataStore()};
    if (!store.students().update(studentId, field, text)) {
        qWarning() << "Erreur update étudiant ID" << studentId << "colonne" << column;
        emit sError(store.lastError());
        return;
    }
    StudentModel* model = mModel();
    if (!model->updateStudentData(studentId, role, text)) {
        qWarning() << "Étudiant non trouvé dans le modèle pour mise à jour:" << studentId;
    }
}
