#include "trendchart.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include <QEvent>
#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QToolTip>
#include <QtMath>

namespace
{
constexpr double kEpsilon = 1e-9;
constexpr double kLabelAngle = 32.0;

const QColor kTextColor(26, 32, 48);
const QColor kMutedColor(95, 105, 124);
const QColor kGridColor(232, 235, 243);
const QColor kAxisColor(184, 190, 207);
const QColor kActualColor(91, 108, 255);
const QColor kTargetColor(230, 154, 76);
const QColor kImprovedColor(47, 143, 123);
const QColor kDeclinedColor(201, 101, 116);

double niceStep(double rawStep)
{
    if (rawStep <= 0.0 || !std::isfinite(rawStep))
        return 1.0;
    const double exponent = std::floor(std::log10(rawStep));
    const double power = std::pow(10.0, exponent);
    const double fraction = rawStep / power;
    double nice = 10.0;
    if (fraction <= 1.0)
        nice = 1.0;
    else if (fraction <= 2.0)
        nice = 2.0;
    else if (fraction <= 5.0)
        nice = 5.0;
    return nice * power;
}

QString valueWithPrefix(double value, TrendMetric metric)
{
    const QString text = formatTrendValue(value, metric);
    return metric == TrendMetric::Rank ? QStringLiteral("#") + text : text;
}
}

TrendChart::TrendChart(QWidget *parent)
    : QWidget(parent)
    , m_emptyMessage(tr("No data available for this selection."))
{
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAccessibleName(tr("Trend chart"));
    setAccessibleDescription(tr("Line chart of actual and target values across exams. "
                                "Hover over a point for details."));
}

void TrendChart::setSeries(const TrendSeries &series)
{
    m_series = series;
    if (m_hovered >= static_cast<int>(m_series.points.size()))
        m_hovered = -1;
    m_geometry = Geometry();
    QToolTip::hideText();

    setAccessibleName(m_series.title.isEmpty() ? tr("Trend chart") : m_series.title);
    update();
}

void TrendChart::setEmptyMessage(const QString &message)
{
    m_emptyMessage = message;
    update();
}

QSize TrendChart::sizeHint() const
{
    return QSize(560, 280);
}

QSize TrendChart::minimumSizeHint() const
{
    return QSize(320, 160);
}

QString TrendChart::examNameAt(int index) const
{
    return m_series.examNames.value(index, tr("Exam %1").arg(index + 1));
}

TrendChart::Axis TrendChart::buildAxis(double minValue, double maxValue) const
{
    Axis axis;

    if (m_series.metric == TrendMetric::Rank) {
        const double minRank = qMax(1.0, std::floor(minValue));
        const double maxRank = qMax(minRank, std::ceil(maxValue));
        const double span = maxRank - minRank;
        const int padding = span >= 1.0 ? qMax(1, static_cast<int>(std::ceil(span * 0.15))) : 1;
        const double low = qMax(1.0, minRank - padding);
        const double high = maxRank + padding;

        const double step = qMax(1.0, niceStep((high - low) / 5.0));
        double start = std::floor(low / step) * step;
        if (start < 1.0)
            start = 1.0;
        const int intervals = qMax(0, static_cast<int>(std::ceil((high - start) / step)));

        for (int index = 0; index <= intervals; ++index)
            axis.ticks.append(start + index * step);
        if (axis.ticks.isEmpty())
            axis.ticks.append(1.0);
        axis.topValue = axis.ticks.first();
        axis.bottomValue = axis.ticks.last();
        return axis;
    }

    double low = minValue;
    double high = maxValue;
    const double span = high - low;
    const double padding = span > kEpsilon ? span * 0.18 : qMax(1.0, std::fabs(high) * 0.25);
    low = qMax(0.0, low - padding);
    high += padding;
    if (high - low < kEpsilon)
        high = low + 1.0;

    double step = niceStep((high - low) / 4.0);
    if (step <= 0.0)
        step = 1.0;
    double tickLow = std::floor(low / step) * step;
    const double tickHigh = std::ceil(high / step) * step;
    if (tickLow < 0.0 && minValue >= 0.0)
        tickLow = 0.0;
    const int intervals = qMax(1, static_cast<int>(std::round((tickHigh - tickLow) / step)));

    for (int index = 0; index <= intervals; ++index) {
        axis.ticks.append(index == intervals ? tickHigh : tickLow + index * step);
    }
    axis.topValue = axis.ticks.last();
    axis.bottomValue = axis.ticks.first();
    return axis;
}

QString TrendChart::pointTooltip(int index) const
{
    if (index < 0 || index >= static_cast<int>(m_series.points.size()))
        return QString();

    const TrendPoint &point = m_series.points[static_cast<std::size_t>(index)];
    const TrendMetric metric = m_series.metric;
    QStringList lines;
    lines << examNameAt(index);

    lines << tr("Actual: %1").arg(point.hasActual ? valueWithPrefix(point.actual, metric)
                                                   : QStringLiteral("-"));
    lines << tr("Target: %1").arg(point.hasTarget ? valueWithPrefix(point.target, metric)
                                                   : QStringLiteral("-"));

    if (point.hasActual) {
        int previous = -1;
        for (int candidate = index - 1; candidate >= 0; --candidate) {
            if (m_series.points[static_cast<std::size_t>(candidate)].hasActual) {
                previous = candidate;
                break;
            }
        }
        if (previous >= 0) {
            const TrendChange change = computeTrendChange(
                m_series.points[static_cast<std::size_t>(previous)].actual, point.actual, metric);
            lines << tr("Change: %1 vs %2")
                         .arg(formatTrendChange(change, metric), examNameAt(previous));
        } else {
            lines << tr("Change: first recorded exam");
        }
    }

    return lines.join(QLatin1Char('\n'));
}

void TrendChart::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    m_geometry = Geometry();

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const QRectF bounds = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    painter.setPen(QPen(QColor(214, 219, 232), 1.0));
    painter.setBrush(QColor(255, 255, 255));
    painter.drawRoundedRect(bounds, 6.0, 6.0);

    QFont titleFont = font();
    titleFont.setBold(true);
    QFont smallFont = font();
    if (smallFont.pointSizeF() > 0.0)
        smallFont.setPointSizeF(qMax(8.0, smallFont.pointSizeF() * 0.72));
    smallFont.setBold(false);

    const QFontMetricsF titleMetrics(titleFont);
    const QFontMetricsF smallMetrics(smallFont);
    const double padX = 16.0;
    const double titleHeight = titleMetrics.height();
    const double smallHeight = smallMetrics.height();
    const double titleTop = 12.0;

    const QString title = m_series.title.isEmpty() ? tr("Trend") : m_series.title;
    painter.setFont(titleFont);
    painter.setPen(kTextColor);
    painter.drawText(QRectF(padX, titleTop, width() - 2.0 * padX, titleHeight),
                     Qt::AlignLeft | Qt::AlignVCenter, title);

    bool hasActualAny = false;
    bool hasTargetAny = false;
    double minValue = std::numeric_limits<double>::max();
    double maxValue = std::numeric_limits<double>::lowest();
    for (const TrendPoint &point : m_series.points) {
        if (point.hasActual) {
            hasActualAny = true;
            minValue = qMin(minValue, point.actual);
            maxValue = qMax(maxValue, point.actual);
        }
        if (point.hasTarget) {
            hasTargetAny = true;
            minValue = qMin(minValue, point.target);
            maxValue = qMax(maxValue, point.target);
        }
    }

    if (!hasActualAny && !hasTargetAny) {
        painter.setFont(smallFont);
        painter.setPen(kMutedColor);
        const QRectF messageRect = bounds.adjusted(padX, titleTop + titleHeight + 10.0,
                                                   -padX, -12.0);
        painter.drawText(messageRect, Qt::AlignCenter | Qt::TextWordWrap, m_emptyMessage);
        return;
    }

    const Axis axis = buildAxis(minValue, maxValue);
    const int pointCount = static_cast<int>(m_series.points.size());

    // ---- Legend -----------------------------------------------------------
    struct LegendEntry
    {
        bool target = false;
        QString label;
        double width = 0.0;
    };
    QVector<LegendEntry> legend;
    double legendWidth = 0.0;
    if (hasActualAny) {
        LegendEntry entry;
        entry.label = tr("Actual");
        entry.width = 28.0 + smallMetrics.horizontalAdvance(entry.label);
        legend.append(entry);
        legendWidth += entry.width + 18.0;
    }
    if (hasTargetAny) {
        LegendEntry entry;
        entry.target = true;
        entry.label = tr("Target");
        entry.width = 28.0 + smallMetrics.horizontalAdvance(entry.label);
        legend.append(entry);
        legendWidth += entry.width + 18.0;
    }
    if (!legend.isEmpty())
        legendWidth -= 18.0;

    const double titleWidth = titleMetrics.horizontalAdvance(title);
    const bool legendOnTitleRow =
        legend.isEmpty() || (padX + titleWidth + 18.0 + legendWidth <= width() - padX);
    const double legendTop =
        legendOnTitleRow ? titleTop + (titleHeight - smallHeight) / 2.0
                         : titleTop + titleHeight + 2.0;
    double summaryTop = titleTop + titleHeight + 2.0;
    if (!legendOnTitleRow)
        summaryTop += smallHeight + 3.0;

    if (!legend.isEmpty()) {
        painter.setFont(smallFont);
        double x = width() - padX - legendWidth;
        const double centerY = legendTop + smallHeight / 2.0;
        for (const LegendEntry &entry : legend) {
            const double lineStart = x;
            const double lineEnd = x + 20.0;
            const double markerX = (lineStart + lineEnd) / 2.0;
            if (entry.target) {
                QPen pen(kTargetColor, 2.0, Qt::CustomDashLine);
                pen.setDashPattern(QVector<qreal>{4.0, 3.0});
                pen.setCapStyle(Qt::RoundCap);
                painter.setPen(pen);
                painter.setBrush(Qt::NoBrush);
                painter.drawLine(QPointF(lineStart, centerY), QPointF(lineEnd, centerY));
                painter.setPen(QPen(kTargetColor, 1.8));
                painter.setBrush(QColor(255, 255, 255));
                painter.drawEllipse(QPointF(markerX, centerY), 3.0, 3.0);
            } else {
                painter.setPen(QPen(kActualColor, 2.2));
                painter.drawLine(QPointF(lineStart, centerY), QPointF(lineEnd, centerY));
                painter.setPen(QPen(QColor(255, 255, 255), 1.2));
                painter.setBrush(kActualColor);
                painter.drawEllipse(QPointF(markerX, centerY), 3.4, 3.4);
            }
            painter.setPen(kMutedColor);
            painter.drawText(QRectF(x + 26.0, legendTop, entry.width - 26.0, smallHeight),
                             Qt::AlignLeft | Qt::AlignVCenter, entry.label);
            x += entry.width + 18.0;
        }
    }

    // ---- Latest value and change summary ---------------------------------
    int lastActual = -1;
    int previousActual = -1;
    for (int index = 0; index < pointCount; ++index) {
        if (m_series.points[static_cast<std::size_t>(index)].hasActual) {
            previousActual = lastActual;
            lastActual = index;
        }
    }

    QString summaryPrefix;
    QString changeText;
    QString summarySuffix;
    QColor changeColor = kMutedColor;
    if (lastActual >= 0) {
        const TrendPoint &latest = m_series.points[static_cast<std::size_t>(lastActual)];
        summaryPrefix = tr("Latest: %1").arg(valueWithPrefix(latest.actual, m_series.metric));
        if (previousActual >= 0) {
            const TrendPoint &previous =
                m_series.points[static_cast<std::size_t>(previousActual)];
            const TrendChange change = computeTrendChange(previous.actual, latest.actual,
                                                          m_series.metric);
            changeText = formatTrendChange(change, m_series.metric);
            if (change.changed)
                changeColor = change.improved ? kImprovedColor : kDeclinedColor;
            summaryPrefix += QStringLiteral("  |  ");
            summarySuffix = tr(" vs %1").arg(examNameAt(previousActual));
        } else {
            summarySuffix = tr("  |  first recorded exam");
        }
    } else {
        summaryPrefix = tr("No actual value recorded yet.");
    }

    painter.setFont(smallFont);
    double summaryX = padX;
    const auto drawSummaryPart = [&](const QString &text, const QColor &color) {
        if (text.isEmpty())
            return;
        painter.setPen(color);
        const double available = qMax(0.0, width() - padX - summaryX);
        painter.drawText(QRectF(summaryX, summaryTop, available, smallHeight),
                         Qt::AlignLeft | Qt::AlignVCenter, text);
        summaryX += smallMetrics.horizontalAdvance(text);
    };
    drawSummaryPart(summaryPrefix, kMutedColor);
    drawSummaryPart(changeText, changeColor);
    drawSummaryPart(summarySuffix, kMutedColor);

    // ---- Plot geometry ----------------------------------------------------
    double maxTickLabelWidth = 0.0;
    for (double tick : axis.ticks) {
        const QString label = m_series.metric == TrendMetric::Rank
                                  ? QStringLiteral("#") + QString::number(qRound(tick))
                                  : formatScore(tick);
        maxTickLabelWidth = qMax(maxTickLabelWidth,
                                 smallMetrics.horizontalAdvance(label));
    }

    const double plotRight = width() - padX - 4.0;
    const double basePlotLeft = padX + maxTickLabelWidth + 10.0;
    const double basePlotWidth = qMax(10.0, plotRight - basePlotLeft);
    const double baseSpacing = pointCount > 0 ? basePlotWidth / pointCount : basePlotWidth;

    double rawLabelWidth = 0.0;
    for (const QString &exam : m_series.examNames)
        rawLabelWidth = qMax(rawLabelWidth, smallMetrics.horizontalAdvance(exam));

    // Long exam names are elided to a budget derived from the available width;
    // the history table and tooltip always carry the full name. Rotated labels
    // also reserve the horizontal overhang of the first label so it can never
    // be clipped by the left edge of the chart.
    const bool likelyRotated = pointCount > 1 && rawLabelWidth > baseSpacing - 10.0;
    const double labelBudget =
        likelyRotated ? qBound(64.0, baseSpacing * 2.2, 160.0) : 160.0;
    QVector<QString> displayLabels;
    displayLabels.reserve(pointCount);
    double maxLabelWidth = 0.0;
    for (const QString &exam : m_series.examNames) {
        QString shown = exam;
        if (smallMetrics.horizontalAdvance(shown) > labelBudget)
            shown = smallMetrics.elidedText(exam, Qt::ElideRight, labelBudget);
        displayLabels.append(shown);
        maxLabelWidth = qMax(maxLabelWidth, smallMetrics.horizontalAdvance(shown));
    }

    const double angleRadians = qDegreesToRadians(kLabelAngle);
    const bool rotateLabels = pointCount > 1 && maxLabelWidth > baseSpacing - 10.0;
    double plotLeft = basePlotLeft;
    if (rotateLabels) {
        const double overhang = maxLabelWidth * std::cos(angleRadians)
                                + smallHeight * std::sin(angleRadians);
        plotLeft = qMax(basePlotLeft, padX + overhang + 2.0);
    }
    const double plotWidth = qMax(10.0, plotRight - plotLeft);
    const double spacing = pointCount > 0 ? plotWidth / pointCount : plotWidth;

    int labelStride = 1;
    double labelAreaHeight = 0.0;
    double projectedLabelWidth = maxLabelWidth;
    if (pointCount > 0) {
        if (rotateLabels) {
            projectedLabelWidth = maxLabelWidth * std::cos(angleRadians)
                                  + smallHeight * std::sin(angleRadians);
            labelStride = qMax(1, static_cast<int>(std::ceil(
                                      (projectedLabelWidth + 8.0) / qMax(1.0, spacing))));
            labelAreaHeight = qMax(
                smallHeight + 10.0,
                maxLabelWidth * std::sin(angleRadians)
                    + smallHeight * std::cos(angleRadians) + 14.0);
        } else {
            labelStride = qMax(1, static_cast<int>(std::ceil(
                                      (maxLabelWidth + 12.0) / qMax(1.0, spacing))));
            labelAreaHeight = smallHeight + 12.0;
        }
    }

    const double plotTop = summaryTop + smallHeight + 8.0;
    const double plotBottom = height() - 14.0 - labelAreaHeight;
    const QRectF plot(plotLeft, plotTop, plotWidth, qMax(30.0, plotBottom - plotTop));

    QVector<double> xPositions(pointCount);
    for (int index = 0; index < pointCount; ++index) {
        xPositions[index] = pointCount == 1
                                ? plot.center().x()
                                : plot.left() + (index + 0.5) * plot.width() / pointCount;
    }

    m_geometry.plot = plot;
    m_geometry.axis = axis;
    m_geometry.positions.resize(pointCount);
    for (int index = 0; index < pointCount; ++index)
        m_geometry.positions[index] = QPointF(xPositions[index], 0.0);
    m_geometry.valid = pointCount > 0;

    const auto yFor = [&](double value) {
        const double span = axis.bottomValue - axis.topValue;
        if (std::fabs(span) < kEpsilon)
            return plot.center().y();
        return plot.top() + (value - axis.topValue) / span * plot.height();
    };

    // ---- Grid, axis labels and tick labels --------------------------------
    painter.setFont(smallFont);
    for (double tick : axis.ticks) {
        const double y = yFor(tick);
        if (y < plot.top() - 0.5 || y > plot.bottom() + 0.5)
            continue;
        painter.setPen(QPen(kGridColor, 1.0));
        painter.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));

        const QString label = m_series.metric == TrendMetric::Rank
                                  ? QStringLiteral("#") + QString::number(qRound(tick))
                                  : formatScore(tick);
        painter.setPen(kMutedColor);
        painter.drawText(QRectF(padX, y - smallHeight / 2.0,
                                plotLeft - padX - 8.0, smallHeight),
                         Qt::AlignRight | Qt::AlignVCenter, label);
    }

    painter.setPen(QPen(QColor(241, 243, 249), 1.0));
    for (int index = 0; index < pointCount; ++index) {
        painter.drawLine(QPointF(xPositions[index], plot.top()),
                         QPointF(xPositions[index], plot.bottom()));
    }

    painter.setPen(QPen(kAxisColor, 1.0));
    painter.drawLine(plot.topLeft(), plot.bottomLeft());
    painter.drawLine(plot.bottomLeft(), plot.bottomRight());

    // X labels, skipped or rotated when they would collide.
    int lastDrawnLabel = -1000;
    const auto drawXLabel = [&](int index) {
        const QString label = displayLabels.value(index, examNameAt(index));
        const double x = xPositions[index];
        painter.setPen(kMutedColor);
        if (rotateLabels) {
            const double labelWidth = smallMetrics.horizontalAdvance(label);
            painter.save();
            painter.translate(x + 3.0, plot.bottom() + 8.0);
            painter.rotate(-kLabelAngle);
            painter.drawText(QRectF(-labelWidth - 2.0, 0.0, labelWidth + 2.0, smallHeight),
                             Qt::AlignRight | Qt::AlignTop, label);
            painter.restore();
        } else {
            const double labelWidth = smallMetrics.horizontalAdvance(label);
            const double left = qBound(bounds.left() + 2.0, x - labelWidth / 2.0,
                                       bounds.right() - 2.0 - labelWidth);
            painter.drawText(QRectF(left, plot.bottom() + 7.0, labelWidth + 2.0,
                                    smallHeight),
                             Qt::AlignLeft | Qt::AlignTop, label);
        }
    };

    for (int index = 0; index < pointCount; index += labelStride) {
        drawXLabel(index);
        lastDrawnLabel = index;
    }
    if (pointCount > 0 && lastDrawnLabel != pointCount - 1) {
        const double needed = rotateLabels ? projectedLabelWidth + 8.0 : maxLabelWidth + 12.0;
        if ((pointCount - 1 - lastDrawnLabel) * spacing >= needed)
            drawXLabel(pointCount - 1);
    }

    // ---- Series -----------------------------------------------------------
    const auto hasValue = [&](int index, bool target) {
        const TrendPoint &point = m_series.points[static_cast<std::size_t>(index)];
        return target ? point.hasTarget : point.hasActual;
    };
    const auto valueAt = [&](int index, bool target) {
        const TrendPoint &point = m_series.points[static_cast<std::size_t>(index)];
        return target ? point.target : point.actual;
    };

    // Soft fill under each continuous run of actual results.
    for (int index = 0; index < pointCount;) {
        if (!hasValue(index, false)) {
            ++index;
            continue;
        }
        int end = index;
        while (end + 1 < pointCount && hasValue(end + 1, false))
            ++end;
        if (end > index) {
            QPainterPath area;
            area.moveTo(xPositions[index], plot.bottom());
            for (int point = index; point <= end; ++point)
                area.lineTo(xPositions[point], yFor(valueAt(point, false)));
            area.lineTo(xPositions[end], plot.bottom());
            area.closeSubpath();
            painter.fillPath(area, QColor(91, 108, 255, 24));
        }
        index = end + 1;
    }

    const auto drawSeriesLine = [&](bool target) {
        QPen pen(target ? kTargetColor : kActualColor, target ? 2.0 : 2.4,
                 target ? Qt::CustomDashLine : Qt::SolidLine);
        if (target)
            pen.setDashPattern(QVector<qreal>{4.0, 3.0});
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);

        for (int index = 0; index < pointCount;) {
            if (!hasValue(index, target)) {
                ++index;
                continue;
            }
            int end = index;
            while (end + 1 < pointCount && hasValue(end + 1, target))
                ++end;
            if (end > index) {
                QPainterPath path;
                path.moveTo(xPositions[index], yFor(valueAt(index, target)));
                for (int point = index + 1; point <= end; ++point)
                    path.lineTo(xPositions[point], yFor(valueAt(point, target)));
                painter.drawPath(path);
            }
            index = end + 1;
        }
    };

    drawSeriesLine(false);
    // Target is drawn on top so the amber dashes stay visible when the target
    // line coincides with the solid actual line.
    drawSeriesLine(true);

    if (m_hovered >= 0 && m_hovered < pointCount) {
        painter.setPen(QPen(QColor(198, 203, 232), 1.0, Qt::DashLine));
        painter.drawLine(QPointF(xPositions[m_hovered], plot.top()),
                         QPointF(xPositions[m_hovered], plot.bottom()));
    }

    // Markers: filled blue dots for actual, unfilled amber rings for targets.
    // The target ring is larger and drawn last, so coincident points show both
    // (amber ring around the blue dot) instead of hiding one series completely.
    for (int index = 0; index < pointCount; ++index) {
        const bool hovered = index == m_hovered;
        if (hasValue(index, false)) {
            const double radius = hovered ? 5.4 : 4.2;
            painter.setPen(QPen(QColor(255, 255, 255), 1.4));
            painter.setBrush(kActualColor);
            painter.drawEllipse(QPointF(xPositions[index], yFor(valueAt(index, false))),
                                radius, radius);
        }
    }
    for (int index = 0; index < pointCount; ++index) {
        if (!hasValue(index, true))
            continue;
        const bool hovered = index == m_hovered;
        const double radius = hovered ? 6.8 : 5.4;
        painter.setPen(QPen(kTargetColor, 2.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(QPointF(xPositions[index], yFor(valueAt(index, true))),
                            radius, radius);
    }

    // Value labels are drawn only when there is room for them; the history
    // table and hover tooltip always carry the exact values.
    if (pointCount <= 8 || spacing >= 34.0) {
        painter.setFont(smallFont);
        for (int index = 0; index < pointCount; ++index) {
            if (!hasValue(index, false))
                continue;
            const QPointF point(xPositions[index], yFor(valueAt(index, false)));
            const QString label = valueWithPrefix(valueAt(index, false), m_series.metric);
            const double labelWidth = smallMetrics.horizontalAdvance(label);
            double labelY = point.y() - smallHeight - 6.0;
            if (labelY < plot.top() + 1.0)
                labelY = point.y() + 6.0;
            const double labelX = qBound(plot.left() + 2.0, point.x() - labelWidth / 2.0,
                                         plot.right() - 2.0 - labelWidth);
            painter.setPen(QColor(43, 58, 103));
            painter.drawText(QRectF(labelX, labelY, labelWidth + 2.0, smallHeight),
                             Qt::AlignLeft | Qt::AlignVCenter, label);
        }
    }
}

void TrendChart::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_geometry.valid || m_geometry.positions.isEmpty()) {
        QWidget::mouseMoveEvent(event);
        return;
    }

    const QPointF position = event->position();
    const QRectF hitArea = m_geometry.plot.adjusted(-12.0, -18.0, 12.0, 26.0);
    if (!hitArea.contains(position)) {
        if (m_hovered != -1) {
            m_hovered = -1;
            QToolTip::hideText();
            update();
        }
        QWidget::mouseMoveEvent(event);
        return;
    }

    int nearest = 0;
    double bestDistance = std::numeric_limits<double>::max();
    for (int index = 0; index < m_geometry.positions.size(); ++index) {
        const double distance = std::fabs(m_geometry.positions.at(index).x() - position.x());
        if (distance < bestDistance) {
            bestDistance = distance;
            nearest = index;
        }
    }

    if (nearest != m_hovered) {
        m_hovered = nearest;
        update();
        const QString text = pointTooltip(nearest);
        if (!text.isEmpty())
            QToolTip::showText(mapToGlobal(position.toPoint()), text, this);
    }
    QWidget::mouseMoveEvent(event);
}

void TrendChart::leaveEvent(QEvent *event)
{
    if (m_hovered != -1 || QToolTip::isVisible()) {
        m_hovered = -1;
        QToolTip::hideText();
        update();
    }
    QWidget::leaveEvent(event);
}
