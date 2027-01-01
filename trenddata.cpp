#include "trenddata.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr double kEpsilon = 1e-9;
constexpr double kScoreDisplayScale = 1000.0;

// Scores are displayed with three decimals. Changes below the displayed
// precision must not turn into "Up 0" / "Down 0"; compare the rounded values
// instead, so "No change" means exactly "the two displayed values are equal".
double roundToScoreDisplayPrecision(double value)
{
    return std::round(value * kScoreDisplayScale) / kScoreDisplayScale;
}

// Standard competition ranking: the highest value gets rank 1 and tied values
// share the same rank. Unavailable entries are ignored.
double competitionRank(const std::vector<double> &values, const std::vector<bool> &available,
                       int studentIndex)
{
    if (studentIndex < 0 || studentIndex >= static_cast<int>(available.size())
        || !available[static_cast<std::size_t>(studentIndex)]) {
        return 0.0;
    }

    const double own = values[static_cast<std::size_t>(studentIndex)];
    int better = 0;
    for (std::size_t index = 0; index < values.size(); ++index) {
        if (static_cast<int>(index) == studentIndex || !available[index])
            continue;
        if (values[index] > own + kEpsilon)
            ++better;
    }
    return static_cast<double>(better + 1);
}
}

QString trendMetricName(TrendMetric metric)
{
    return metric == TrendMetric::Score ? QStringLiteral("Score") : QStringLiteral("Rank");
}

QString formatTrendValue(double value, TrendMetric metric)
{
    if (metric == TrendMetric::Score)
        return formatScore(value);
    return QString::number(qRound(value));
}

TrendChange computeTrendChange(double previous, double current, TrendMetric metric)
{
    TrendChange change;
    change.hasPrevious = true;

    if (metric == TrendMetric::Score) {
        const double delta = roundToScoreDisplayPrecision(current)
                             - roundToScoreDisplayPrecision(previous);
        if (std::fabs(delta) < 0.0005)
            return change;
        change.changed = true;
        change.improved = delta > 0.0;
        change.amount = std::fabs(delta);
        return change;
    }

    const double delta = current - previous;
    if (std::fabs(delta) <= kEpsilon)
        return change;

    change.changed = true;
    change.improved = delta < 0.0;
    change.amount = std::fabs(delta);
    return change;
}

QString formatTrendChange(const TrendChange &change, TrendMetric metric)
{
    if (!change.hasPrevious)
        return QStringLiteral("-");
    if (!change.changed)
        return QStringLiteral("No change");

    const QString direction = change.improved ? QStringLiteral("Up ") : QStringLiteral("Down ");
    if (metric == TrendMetric::Score)
        return direction + formatScore(change.amount);

    const int places = qMax(1, qRound(change.amount));
    return direction + QString::number(places)
           + (places == 1 ? QStringLiteral(" place") : QStringLiteral(" places"));
}

TrendSeries buildTrend(const Database &database, int studentIndex, int subjectIndex,
                       TrendMetric metric)
{
    TrendSeries series;
    series.metric = metric;
    series.examNames = database.exams();
    series.points.resize(static_cast<std::size_t>(database.exams().count()));

    if (studentIndex < 0
        || studentIndex >= static_cast<int>(database.students().size())) {
        series.title = QStringLiteral("Trend");
        return series;
    }

    const Student &student = database.students()[static_cast<std::size_t>(studentIndex)];
    series.studentId = student.id;
    series.studentName = student.name;

    const int subjectCount = database.subjects().count();
    const bool total = subjectIndex < 0 || subjectIndex >= subjectCount;
    series.scopeLabel = total ? QStringLiteral("Total") : database.subjects().at(subjectIndex);
    series.title = QStringLiteral("%1 - %2 %3")
                       .arg(student.name, series.scopeLabel, trendMetricName(metric));

    const int examCount = database.exams().count();
    const int studentCount = static_cast<int>(database.students().size());

    for (int examIndex = 0; examIndex < examCount; ++examIndex) {
        TrendPoint &point = series.points[static_cast<std::size_t>(examIndex)];

        if (!total) {
            const Subject *subject = database.cell(studentIndex, examIndex, subjectIndex);
            if (subject == nullptr)
                continue;
            if (metric == TrendMetric::Score) {
                point.hasActual = subject->hasActual();
                point.actual = subject->realScore();
                point.hasTarget = subject->hasGoal();
                point.target = subject->goalScore();
            } else {
                if (subject->realRank() > 0) {
                    point.hasActual = true;
                    point.actual = subject->realRank();
                }
                if (subject->hasGoal()) {
                    point.hasTarget = true;
                    point.target = subject->goalRank();
                }
            }
            continue;
        }

        // A total is only meaningful when every subject has a recorded value:
        // a missing subject is not the same thing as a zero. Compute the
        // per-student totals once, then either report this student's totals or
        // rank them against the rest of the class. Ranks are not stored for
        // totals, so they are derived here; tied totals share a rank.
        std::vector<double> actualTotals(static_cast<std::size_t>(studentCount), 0.0);
        std::vector<double> targetTotals(static_cast<std::size_t>(studentCount), 0.0);
        std::vector<bool> actualComplete(static_cast<std::size_t>(studentCount), false);
        std::vector<bool> targetComplete(static_cast<std::size_t>(studentCount), false);

        if (subjectCount > 0) {
            for (int candidateIndex = 0; candidateIndex < studentCount; ++candidateIndex) {
                const Student &candidate =
                    database.students()[static_cast<std::size_t>(candidateIndex)];
                if (examIndex >= static_cast<int>(candidate.exams.size()))
                    continue;
                const Exam &exam = candidate.exams[static_cast<std::size_t>(examIndex)];
                if (static_cast<int>(exam.subjects.size()) < subjectCount)
                    continue;

                double actualSum = 0.0;
                double targetSum = 0.0;
                bool allActual = true;
                bool allTarget = true;
                for (int subject = 0; subject < subjectCount; ++subject) {
                    const Subject &entry = exam.subjects[static_cast<std::size_t>(subject)];
                    if (entry.hasActual())
                        actualSum += entry.realScore();
                    else
                        allActual = false;
                    if (entry.hasGoal())
                        targetSum += entry.goalScore();
                    else
                        allTarget = false;
                }
                actualTotals[static_cast<std::size_t>(candidateIndex)] = actualSum;
                targetTotals[static_cast<std::size_t>(candidateIndex)] = targetSum;
                actualComplete[static_cast<std::size_t>(candidateIndex)] = allActual;
                targetComplete[static_cast<std::size_t>(candidateIndex)] = allTarget;
            }
        }

        const bool selectedActual =
            actualComplete[static_cast<std::size_t>(studentIndex)];
        const bool selectedTarget =
            targetComplete[static_cast<std::size_t>(studentIndex)];

        if (metric == TrendMetric::Score) {
            if (selectedActual) {
                point.hasActual = true;
                point.actual = actualTotals[static_cast<std::size_t>(studentIndex)];
            }
            if (selectedTarget) {
                point.hasTarget = true;
                point.target = targetTotals[static_cast<std::size_t>(studentIndex)];
            }
        } else {
            if (selectedActual) {
                point.hasActual = true;
                point.actual = competitionRank(actualTotals, actualComplete, studentIndex);
            }
            if (selectedTarget) {
                point.hasTarget = true;
                point.target = competitionRank(targetTotals, targetComplete, studentIndex);
            }
        }
    }

    return series;
}
