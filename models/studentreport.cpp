#include "studentreport.h"
#include "datastore.h"
#include "misc.h"
#include "preferences.h"

std::optional<StudentReport> StudentReport::build(int studentId, int semestre) {
    auto &store {dal::dataStore()};
    const auto student {store.students().find(studentId)};
    if (!student)
        return std::nullopt;
    const QDate today {QDate::currentDate()};
    StudentReport report;
    report.student = *student;
    report.modules = store.statistics().byModuleForStudent(studentId, semestre, today);
    for (const StatRow &m : report.modules)
        report.total += m.tally;
    report.details = store.absences().findDetailsForStudent(studentId, semestre, today);
    return report;
}

QString StudentReport::hours(int minutes) {
    return QString("%1 h %2").arg(minutes / 60).arg(minutes % 60, 2, 10, QChar('0'));
}

StudentReportModel::StudentReportModel(QObject *parent)
    : QObject{parent}
{}

QVariantMap StudentReportModel::report(int studentId, int semestre) const {
    const auto report {StudentReport::build(studentId, semestre)};
    if (!report)
        return {};
    auto toMap = [](const QString &label, const PresenceTally &t) {
        return QVariantMap{{"label", label}, {"marked", t.marked()}, {"present", t.present}, {"absent", t.absent},
                           {"excused", t.excused}, {"late", t.late}, {"hours", StudentReport::hours(t.absentMinutes)},
                           {"rate", Preferences::instance().absenceRate(t)}};
    };
    QVariantList modules, details;
    for (const StatRow &m : report->modules)
        modules << toMap(m.label, m.tally);
    for (const AbsenceDetail &d : report->details) {
        details << QVariantMap{{"date", QDate::fromString(d.date, "yyyy-MM-dd").toString("dd/MM/yyyy")}, {"start", d.start},
                               {"end", am::calculateEndTime(d.start, d.duration)}, {"module", d.module}, {"type", d.type},
                               {"presenceId", d.presenceId}, {"presence", d.presence}, {"note", d.note}};
    }
    const StudentRecord &s {report->student};
    return {{"name", (s.lastName + " " + s.firstName).trimmed()}, {"inscri", s.inscri}, {"mail", s.mail.trimmed()},
            {"section", s.section}, {"modules", modules}, {"total", toMap("Total", report->total)}, {"details", details}};
}

int StudentReportModel::currentSemestre() const {
    const int month {QDate::currentDate().month()};
    return month >= 2 && month <= 8 ? 2 : 1;
}
