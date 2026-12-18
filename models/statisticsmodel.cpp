#include "statisticsmodel.h"
#include "datastore.h"
#include <QDate>
#include <algorithm>

StatisticsModel::StatisticsModel(QObject *parent)
    : QObject{parent}
{}

namespace {
    int marked(const PresenceTally &t) {
        return t.present + t.absent + t.late + t.excused;
    }
    double rate(const PresenceTally &t) {
        const int total {marked(t)};
        return total ? 100.0 * t.absent / total : 0.0;
    }
}

QVariantMap StatisticsModel::toMap(const StatRow &row) {
    return {
        {"id", row.id}, {"label", row.label}, {"detail", row.detail},
        {"sessions", row.sessions}, {"past", row.past}, {"planned", row.planned}, {"students", row.students},
        {"present", row.tally.present}, {"absent", row.tally.absent}, {"late", row.tally.late},
        {"excused", row.tally.excused}, {"unmarked", row.tally.unmarked},
        {"marked", marked(row.tally)}, {"rate", rate(row.tally)}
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
        total.present += row.tally.present;
        total.absent += row.tally.absent;
        total.late += row.tally.late;
        total.excused += row.tally.excused;
        total.unmarked += row.tally.unmarked;
    }
    const auto students {stats.byStudent(sectionId, semestre, moduleId, today)};
    // Seuls les étudiants dont au moins une présence a été saisie
    auto above = [&students](double threshold) {
        return static_cast<int>(std::count_if(students.cbegin(), students.cend(), [threshold](const StatRow &s) {
            return marked(s.tally) > 0 && rate(s.tally) > threshold;
        }));
    };
    return {
        {"sessions", sessions}, {"past", past}, {"planned", planned}, {"students", students.size()},
        {"rate", rate(total)}, {"above15", above(15)}, {"above30", above(30)},
        {"present", total.present}, {"absent", total.absent}, {"late", total.late},
        {"excused", total.excused}, {"unmarked", total.unmarked}, {"marked", marked(total)}
    };
}
