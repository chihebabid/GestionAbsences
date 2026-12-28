#include "statisticsmodel.h"
#include "datastore.h"
#include "preferences.h"
#include <QDate>
#include <algorithm>

StatisticsModel::StatisticsModel(QObject *parent)
    : QObject{parent}
{}

namespace {
    // Règles de calcul choisies dans les préférences
    double rate(const PresenceTally &t) {
        return Preferences::instance().absenceRate(t);
    }
}

QVariantMap StatisticsModel::toMap(const StatRow &row) {
    return {
        {"id", row.id}, {"label", row.label}, {"detail", row.detail},
        {"sessions", row.sessions}, {"past", row.past}, {"planned", row.planned}, {"students", row.students},
        {"present", row.tally.present}, {"absent", row.tally.absent}, {"late", row.tally.late},
        {"excused", row.tally.excused}, {"unmarked", row.tally.unmarked},
        {"marked", row.tally.marked()}, {"rate", rate(row.tally)}
    };
}

QVariantList StatisticsModel::toList(const QList<StatRow> &rows) {
    QVariantList list;
    for (const StatRow &row : rows)
        list << toMap(row);
    return list;
}

QVariantList StatisticsModel::moduleStats(int sectionId, int semestre) const {
    return toList(dal::dataStore().statistics().byModule(sectionId, semestre, QDate::currentDate()));
}

QVariantList StatisticsModel::sectionStats(int semestre) const {
    return toList(dal::dataStore().statistics().bySection(semestre, QDate::currentDate()));
}

QVariantList StatisticsModel::sessionStats(int sectionId, int semestre, int moduleId) const {
    QVariantList list;
    for (const StatRow &row : dal::dataStore().statistics().bySession(sectionId, semestre, moduleId, QDate::currentDate())) {
        QVariantMap map {toMap(row)};
        // Date affichée au format jj/mm
        map["label"] = QDate::fromString(row.label, "yyyy-MM-dd").toString("dd/MM");
        list << map;
    }
    return list;
}

QVariantList StatisticsModel::studentStats(int sectionId, int semestre, int moduleId) const {
    auto rows {dal::dataStore().statistics().byStudent(sectionId, semestre, moduleId, QDate::currentDate())};
    std::stable_sort(rows.begin(), rows.end(), [](const StatRow &a, const StatRow &b) {
        return rate(a.tally) > rate(b.tally);
    });
    return toList(rows);
}

QVariantMap StatisticsModel::overview(int sectionId, int semestre, int moduleId) const {
    auto &stats {dal::dataStore().statistics()};
    const QDate today {QDate::currentDate()};
    int sessions {}, past {}, planned {};
    PresenceTally total;
    for (const StatRow &row : stats.byModule(sectionId, semestre, today)) {
        if (moduleId >= 0 && row.id != moduleId)
            continue;
        sessions += row.sessions;
        past += row.past;
        planned += row.planned;
        total += row.tally;
    }
    const auto students {stats.byStudent(sectionId, semestre, moduleId, today)};
    // Seuls les étudiants dont au moins une présence a été saisie
    auto above = [&students](double threshold) {
        return static_cast<int>(std::count_if(students.cbegin(), students.cend(), [threshold](const StatRow &s) {
            return s.tally.marked() > 0 && rate(s.tally) > threshold;
        }));
    };
    return {
        {"sessions", sessions}, {"past", past}, {"planned", planned}, {"students", students.size()},
        {"rate", rate(total)}, {"aboveWarning", above(Preferences::instance().warningThreshold())},
        {"aboveCritical", above(Preferences::instance().criticalThreshold())},
        {"present", total.present}, {"absent", total.absent}, {"late", total.late},
        {"excused", total.excused}, {"unmarked", total.unmarked}, {"marked", total.marked()}
    };
}
