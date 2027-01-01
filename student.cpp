#include "student.h"

#include <cmath>
#include <utility>

#include <QStringList>

namespace
{
int nonNegative(int value)
{
    return value < 0 ? 0 : value;
}

double nonNegativeScore(double value)
{
    if (!std::isfinite(value) || value <= 0.0)
        return 0.0;
    // Keep the stored value identical to what the UI can show and what a user
    // can type again: scores are displayed with three decimals. Very large
    // values skip the scaling to avoid overflowing the rounding multiplication.
    if (value >= 1e12)
        return value;
    return std::round(value * 1000.0) / 1000.0;
}
}

QString formatScore(double value)
{
    if (!std::isfinite(value))
        return QStringLiteral("0");

    QString text = QString::number(value, 'f', 3);
    while (text.endsWith(QLatin1Char('0')))
        text.chop(1);
    if (text.endsWith(QLatin1Char('.')))
        text.chop(1);
    if (text == QLatin1String("-0"))
        text = QStringLiteral("0");
    return text;
}

Subject::Subject(int goalRank, int realRank, double goalScore, double realScore)
    : m_goalRank(nonNegative(goalRank))
    , m_realRank(nonNegative(realRank))
    , m_goalScore(nonNegativeScore(goalScore))
    , m_realScore(nonNegativeScore(realScore))
{
}

QString Subject::toText() const
{
    if (!hasGoal())
        return formatScore(m_realScore) + QLatin1Char(',') + QString::number(m_realRank);

    return formatScore(m_realScore) + QLatin1Char('/') + formatScore(m_goalScore)
           + QLatin1Char(',') + QString::number(m_realRank) + QLatin1Char('/')
           + QString::number(m_goalRank);
}

std::optional<Subject> Subject::fromText(const QString &text)
{
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty())
        return Subject();

    const QStringList parts = trimmed.split(QLatin1Char(','));
    if (parts.size() != 2)
        return std::nullopt;

    const QStringList scoreParts = parts.at(0).split(QLatin1Char('/'));
    const QStringList rankParts = parts.at(1).split(QLatin1Char('/'));
    if (scoreParts.size() != rankParts.size())
        return std::nullopt;
    if (scoreParts.size() != 1 && scoreParts.size() != 2)
        return std::nullopt;

    bool ok = false;
    const double realScore = scoreParts.at(0).trimmed().toDouble(&ok);
    if (!ok || !std::isfinite(realScore) || realScore < 0.0)
        return std::nullopt;

    const int realRank = rankParts.at(0).trimmed().toInt(&ok);
    if (!ok || realRank < 0)
        return std::nullopt;

    if (scoreParts.size() == 1)
        return Subject(0, realRank, 0.0, realScore);

    const double goalScore = scoreParts.at(1).trimmed().toDouble(&ok);
    if (!ok || !std::isfinite(goalScore) || goalScore < 0.0)
        return std::nullopt;

    const int goalRank = rankParts.at(1).trimmed().toInt(&ok);
    if (!ok || goalRank < 0)
        return std::nullopt;

    // "0/0" targets carry no target; a half-specified target is ambiguous.
    if (goalScore == 0.0 && goalRank == 0)
        return Subject(0, realRank, 0.0, realScore);
    if (goalScore == 0.0 || goalRank == 0)
        return std::nullopt;

    return Subject(goalRank, realRank, goalScore, realScore);
}

Student::Student(QString setName, QString setId)
    : name(std::move(setName))
    , id(std::move(setId))
{
}
