#include "summarytablemodel.h"
#include "datastore.h"
#include "preferences.h"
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
        case PercentageRole: return absencePercentage(etud);
        case JustifiedRole: return etud.nbJustified;
        case MailRole: return etud.mail;
        case AbsenceTextRole: return absenceText(etud);
        case Qt::DisplayRole:
            switch (index.column()) {
                case 0: return etud.inscri;
                case 1: return etud.lastName;
                case 2: return etud.firstName;
                case 3: return etud.nbAbsences;
                case 4: return absencePercentage(etud);
            }
    }
    return {};
}

QHash<int, QByteArray> SummaryTableModel::roleNames() const {
    return {
        {InscriRole, "inscri"}, {LastNameRole, "lastName"},
        {FirstNameRole, "firstName"},
        {NbAbsenceRole, "presence"}, {PercentageRole, "percentage"},
        {JustifiedRole, "justified"}, {MailRole, "mail"}, {AbsenceTextRole, "absenceText"}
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

int SummaryTableModel::studentId(int row) const {
    return row >= 0 && row < m_data.size() ? m_data[row].id : -1;
}

QStringList SummaryTableModel::mailsAbove(double threshold) const {
    QStringList mails;
    for (const StudentAbsence &e : m_data) {
        if (!e.mail.trimmed().isEmpty() && absencePercentage(e) > threshold)
            mails << e.mail.trimmed();
    }
    return mails;
}

QVariantList SummaryTableModel::studentsAbove(double threshold) const {
    QVariantList students;
    for (const StudentAbsence &e : m_data) {
        const double rate {absencePercentage(e)};
        if (!e.mail.trimmed().isEmpty() && rate > threshold)
            students << QVariantMap{{"name", e.lastName + " " + e.firstName}, {"mail", e.mail.trimmed()}, {"rate", rate}};
    }
    return students;
}

QStringList SummaryTableModel::withoutMailAbove(double threshold) const {
    QStringList names;
    for (const StudentAbsence &e : m_data) {
        if (e.mail.trimmed().isEmpty() && absencePercentage(e) > threshold)
            names << e.lastName + " " + e.firstName;
    }
    return names;
}

int SummaryTableModel::copyMailsAbove(double threshold) const {
    const QStringList mails {mailsAbove(threshold)};
    if (!mails.isEmpty())
        QGuiApplication::clipboard()->setText(mails.join("; "));
    return mails.size();
}

QString SummaryTableModel::moduleName() const {
    return m_info.module;
}

double SummaryTableModel::absencePercentage(const StudentAbsence &student) const {
    return Preferences::instance().absenceRate(student.tally);
}

QString SummaryTableModel::absenceText(const StudentAbsence &student) const {
    const Preferences &preferences {Preferences::instance()};
    QString text {QString::number(student.nbAbsences)};
    if (preferences.hourly() && student.nbAbsences > 0) {
        const int minutes {student.tally.absentMinutes};
        text += QString(" (%1 h %2)").arg(minutes / 60).arg(minutes % 60, 2, 10, QChar('0'));
    }
    if (student.nbJustified > 0)
        text += QString(" + %1 J").arg(student.nbJustified);
    if (preferences.latePerAbsence() > 0 && student.tally.late > 0)
        text += QString(" + %1 R").arg(student.tally.late);
    return text;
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

