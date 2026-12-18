#include "summarytablemodel.h"
#include "datastore.h"
#include <QClipboard>
#include <QDate>
#include <QGuiApplication>

SummaryTableModel::SummaryTableModel(QObject *parent)
    : QAbstractTableModel{parent} {
}

int SummaryTableModel::rowCount(const QModelIndex &parent) const {
    Q_UNUSED(parent);
    return m_data.size();
}

int SummaryTableModel::columnCount(const QModelIndex &parent) const {
    Q_UNUSED(parent);
    return c_columncount;
}

QVariant SummaryTableModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid())
        return {};
    const StudentAbsence &etud = m_data[index.row()];
    switch (role) {
        case InscriRole: return etud.inscri;
        case LastNameRole: return etud.lastName;
        case FirstNameRole: return etud.firstName;
        case NbAbsenceRole: return etud.nbAbsences;
        case PercentageRole: return absencePercentage(etud.nbAbsences);
        case JustifiedRole: return etud.nbJustified;
        case MailRole: return etud.mail;
        case Qt::DisplayRole:
            switch (index.column()) {
                case 0: return etud.inscri;
                case 1: return etud.lastName;
                case 2: return etud.firstName;
                case 3: return etud.nbAbsences;
                case 4: return absencePercentage(etud.nbAbsences);
            }
    }
    return {};
}

QHash<int, QByteArray> SummaryTableModel::roleNames() const {
    return {
        {InscriRole, "inscri"}, {LastNameRole, "lastName"},
        {FirstNameRole, "firstName"},
        {NbAbsenceRole, "presence"}, {PercentageRole, "percentage"},
        {JustifiedRole, "justified"}, {MailRole, "mail"}
    };
}

void SummaryTableModel::loadAbsencesListForModule(const int idModule, const QVariantList &typeIds) {
    auto &store {dal::dataStore()};

    m_module_id = idModule;
    m_type_ids = typeIds;
    beginResetModel();
    m_data.clear();
    m_types_course.clear();
    // Pas d'informations d'un module consulté précédemment (impression, export)
    m_info = {};
    if (typeIds.isEmpty() || idModule < 0) {
        setNbSessions(0);
        setNbTotalSessions(0);
        m_nb_unmarked_sessions = 0;
        endResetModel();
        return;
    }
    QList<int> types;
    for (const QVariant &id : typeIds)
        types << id.toInt();
    const QDate today {QDate::currentDate()};

    // Fill m_types_course
    m_types_course = store.courseTypes().findLabels(types).join(", ");

    // Effectuées : passées et pointées. Les séances passées sans appel fausseraient le pourcentage
    const int past {store.sessions().count(idModule, types, today)};
    setNbSessions(store.sessions().count(idModule, types, today, true));
    m_nb_unmarked_sessions = past - nbSessions();
    setNbTotalSessions(store.sessions().count(idModule, types));

    // Absences par étudiant (une seule requête)
    m_data = store.absences().summarize(idModule, types, today);

    // Load info: section name, module, etc.
    if (const auto info {store.modules().findInfo(idModule)}) {
        m_info = *info;
    }
    endResetModel();
}

void SummaryTableModel::setNbSessions(const int nb) {
    m_nb_sessions = nb;
}

int SummaryTableModel::nbSessions() const {
    return m_nb_sessions;
}

void SummaryTableModel::setNbTotalSessions(const int nb) {
    m_nb_total_sessions = nb;
}

int SummaryTableModel::nbUnmarkedSessions() const {
    return m_nb_unmarked_sessions;
}

int SummaryTableModel::nbTotalSessions() const {
    return m_nb_total_sessions;
}

void SummaryTableModel::reload() {
    loadAbsencesListForModule(m_module_id, m_type_ids);
}

QVariantList SummaryTableModel::absenceDetails(int row) const {
    QVariantList result;
    if (row < 0 || row >= m_data.size())
        return result;
    QList<int> types;
    for (const QVariant &id : m_type_ids)
        types << id.toInt();
    const auto details {dal::dataStore().absences().findDetails(m_data[row].id, m_module_id, types, QDate::currentDate())};
    for (const AbsenceDetail &d : details) {
        result << QVariantMap{
            {"absenceId", d.absenceId},
            {"date", QDate::fromString(d.date, "yyyy-MM-dd").toString("dd/MM/yyyy")},
            {"start", d.start},
            {"end", am::calculateEndTime(d.start, d.duration)},
            {"type", d.type},
            {"presenceId", d.presenceId},
            {"presence", d.presence},
            {"note", d.note}
        };
    }
    return result;
}

QVariantList SummaryTableModel::presenceStats(int row) const {
    QVariantList result;
    if (row < 0 || row >= m_data.size())
        return result;
    QList<int> types;
    for (const QVariant &id : m_type_ids)
        types << id.toInt();
    const auto counts {dal::dataStore().absences().countByPresence(m_data[row].id, m_module_id, types, QDate::currentDate())};
    for (const PresenceCount &c : counts) {
        result << QVariantMap{
            {"presenceId", c.presenceId},
            // L'état "non marqué" n'a pas de libellé dans la base
            {"label", c.presenceId == PresenceId::Unmarked || c.presence.isEmpty() ? QString("Non marqué") : c.presence},
            {"count", c.count}
        };
    }
    return result;
}

bool SummaryTableModel::setAbsenceNote(int absenceId, const QString &note) {
    return dal::dataStore().absences().setNote(absenceId, note);
}

bool SummaryTableModel::setAbsenceJustified(int absenceId, bool justified) {
    if (!dal::dataStore().absences().setPresence(absenceId, justified ? PresenceId::Excused : PresenceId::Absent))
        return false;
    reload();
    return true;
}

QStringList SummaryTableModel::mailsAbove(double threshold) const {
    QStringList mails;
    for (const StudentAbsence &e : m_data) {
        if (!e.mail.trimmed().isEmpty() && absencePercentage(e.nbAbsences) > threshold)
            mails << e.mail.trimmed();
    }
    return mails;
}

int SummaryTableModel::copyMailsAbove(double threshold) const {
    const QStringList mails {mailsAbove(threshold)};
    QGuiApplication::clipboard()->setText(mails.join("; "));
    return mails.size();
}

QString SummaryTableModel::moduleName() const {
    return m_info.module;
}

double SummaryTableModel::absencePercentage(const int nbAbsences) const {
    return nbSessions() ? (nbAbsences * 100.0) / nbSessions() : 0.0;
}

am::Info_t SummaryTableModel::getCurrentInfo() const {
    return m_info;
}

const QList<StudentAbsence> &SummaryTableModel::getStudentList() const {
    return m_data;
}

const QString SummaryTableModel::getCourseTypeList() const {
    return m_types_course;
}

