#include "studentmanager.h"
#include "studentmodel.h"
#include "datastore.h"
#include <QFile>
#include <QUrl>

StudentManager::StudentManager(QObject *parent)
    : BaseManager{new StudentModel{parent},parent}
{}


void StudentManager::fetchForSection(const int id_section) {
    auto &store {dal::dataStore()};
    if (!store.connection().isOpen()) {
        qWarning() << "Base de données non ouverte !";
        emit sError(QString{"Base de données non ouverte !"});
        return;
    }
    //beginResetModel();
    //m_data.clear();
    std::vector<std::shared_ptr<base_struct_t>> students;
    const auto records {store.students().findBySection(id_section)};
    if (!store.lastError().isEmpty()) {
        emit sError(store.lastError());
        return;
    }

    for (const StudentRecord &r : records) {
        Student e;
        e.id = r.id;
        e.inscri = r.inscri;
        e.name = r.lastName;
        e.firstName = r.firstName;
        e.mail = r.mail;
        e.sectionId=id_section;
        students.emplace_back(std::make_shared<Student>(e));
    }
    m_model->set(students);
}

void StudentManager::fetch() {

}

void StudentManager::importCSV(const QUrl &url,const int sectionId) {
    QString cheminFichier {QUrl(url).toLocalFile()};
    QFile fichier(cheminFichier);

    if (!fichier.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "Impossible d’ouvrir le fichier :" << cheminFichier;
        return ;
    }
    QTextStream flux(&fichier);
    bool premiereLigne = true;

    while (!flux.atEnd()) {
        QString ligne = flux.readLine().trimmed();
        if (ligne.isEmpty())
            continue;

        if (premiereLigne) {
            premiereLigne = false; // ignorer l'entête
            continue;
        }

        QStringList champs = ligne.split(',', Qt::SkipEmptyParts);
        qDebug()<<"Nombre de champs:"<<champs.size();
        if (champs.size() < 4)
            continue;

        StudentRecord e;
        e.inscri = champs[0].trimmed();
        e.lastName = champs[1].trimmed();
        e.firstName = champs[2].trimmed();
        e.mail = champs[3].trimmed();
        // Enregistrement de l'étudiant
        if (!dal::dataStore().students().insert(e, sectionId)) {
            return;
        }

    }

    fichier.close();
    fetchForSection(sectionId);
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
    auto &store {dal::dataStore()};
    if (!store.students().update(studentId, field, value.toString())) {
        qWarning() << "Erreur update étudiant ID" << studentId << "colonne" << column;
        emit sError(store.lastError());
        return;
    }
    StudentModel* model = mModel();
    if (!model->updateStudentData(studentId, role, value)) {
        qWarning() << "Étudiant non trouvé dans le modèle pour mise à jour:" << studentId;
    }
}
