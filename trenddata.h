#ifndef TRENDDATA_H
#define TRENDDATA_H

#include <vector>

#include <QString>
#include <QStringList>

#include "database.h"

enum class TrendMetric
{
    Score,
    Rank
};

struct TrendPoint
{
    bool hasActual = false;
    double actual = 0.0;
    bool hasTarget = false;
    double target = 0.0;
};

struct TrendSeries
{
    QString title;
    QString studentId;
    QString studentName;
    // "Total" or the selected subject name.
    QString scopeLabel;
    TrendMetric metric = TrendMetric::Score;
    QStringList examNames;
    // One entry per exam, in the order of examNames.
    std::vector<TrendPoint> points;
};

struct TrendChange
{
    bool hasPrevious = false;
    bool changed = false;
    bool improved = false;
    // Magnitude: score points or rank places, always non-negative.
    double amount = 0.0;
};

// Builds the series for one student. subjectIndex < 0 selects the total.
// The title and series shape are always filled in, even when there is no data.
TrendSeries buildTrend(const Database &database, int studentIndex, int subjectIndex,
                       TrendMetric metric);

// "Score" / "Rank".
QString trendMetricName(TrendMetric metric);

QString formatTrendValue(double value, TrendMetric metric);

// Compares two recorded actual values. Higher scores and lower ranks improve.
TrendChange computeTrendChange(double previous, double current, TrendMetric metric);

// "-", "No change", "Up 0.3", "Down 2 places", ...
QString formatTrendChange(const TrendChange &change, TrendMetric metric);

#endif // TRENDDATA_H
