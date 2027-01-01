#ifndef TRENDCHART_H
#define TRENDCHART_H

#include <QRectF>
#include <QVector>
#include <QWidget>

#include "trenddata.h"

// A small, dependency-free line chart drawn with QPainter. It plots actual
// values (solid line) and targets (dashed line) across exams, supports an
// inverted rank axis, shows value labels for actual results, and exposes
// per-exam details through hover tooltips.
class TrendChart : public QWidget
{
    Q_OBJECT

public:
    explicit TrendChart(QWidget *parent = nullptr);

    void setSeries(const TrendSeries &series);
    const TrendSeries &series() const { return m_series; }

    void setEmptyMessage(const QString &message);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    struct Axis
    {
        // Numeric values shown at the top and bottom edges of the plot. For
        // rank charts topValue is the best (lowest) rank, so rank 1 sits at
        // the top; for score charts topValue is the highest score.
        double topValue = 0.0;
        double bottomValue = 1.0;
        QVector<double> ticks;
    };

    struct Geometry
    {
        bool valid = false;
        QRectF plot;
        Axis axis;
        // One entry per exam: the x position of the point. y is unused.
        QVector<QPointF> positions;
    };

    Axis buildAxis(double minValue, double maxValue) const;
    QString pointTooltip(int index) const;
    QString examNameAt(int index) const;

    TrendSeries m_series;
    Geometry m_geometry;
    int m_hovered = -1;
    QString m_emptyMessage;
};

#endif // TRENDCHART_H
