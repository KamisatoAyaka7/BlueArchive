#include "trendviewer.h"

#include "trendchart.h"
#include "utils.h"

#include <QAbstractItemView>
#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QSplitter>
#include <QTableWidget>
#include <QToolBar>
#include <QVBoxLayout>

namespace
{
QWidget *createIconLabel(QWidget *parent, const QString &iconName, const QString &text,
                         QLabel **iconOut = nullptr)
{
    auto *container = new QWidget(parent);
    auto *layout = new QHBoxLayout(container);
    layout->setContentsMargins(8, 0, 2, 0);
    layout->setSpacing(4);

    auto *icon = new QLabel(container);
    icon->setPixmap(loadIcon(iconName).pixmap(QSize(18, 18)));
    layout->addWidget(icon);

    auto *label = new QLabel(text, container);
    layout->addWidget(label);

    if (iconOut != nullptr)
        *iconOut = icon;
    return container;
}

QTableWidgetItem *readOnlyItem(const QString &text, const QColor &color = QColor(26, 32, 48))
{
    auto *item = new QTableWidgetItem(text);
    item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    item->setForeground(QBrush(color));
    return item;
}
}

TrendViewer::TrendViewer(Database &database, const QString &studentId, int subjectIndex,
                         QWidget *parent)
    : QWidget(parent)
    , m_database(database)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 4, 8, 8);
    layout->setSpacing(6);

    auto *toolbar = new QToolBar(this);
    toolbar->setObjectName(QStringLiteral("trendToolbar"));
    toolbar->setMovable(false);
    toolbar->setFloatable(false);
    toolbar->setIconSize(QSize(18, 18));
    layout->addWidget(toolbar);

    toolbar->addWidget(createIconLabel(toolbar, QStringLiteral("student"), tr("Student")));
    m_studentBox = new QComboBox(toolbar);
    m_studentBox->setObjectName(QStringLiteral("studentBox"));
    m_studentBox->setAccessibleName(tr("Student"));
    m_studentBox->setToolTip(tr("Student to inspect"));
    m_studentBox->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_studentBox->setMinimumContentsLength(8);
    for (const Student &student : m_database.students())
        m_studentBox->addItem(student.name, student.id);
    m_studentBox->setEnabled(!m_database.students().empty());
    toolbar->addWidget(m_studentBox);

    toolbar->addWidget(createIconLabel(toolbar, QStringLiteral("subject"), tr("Subject")));
    m_subjectBox = new QComboBox(toolbar);
    m_subjectBox->setObjectName(QStringLiteral("subjectBox"));
    m_subjectBox->setAccessibleName(tr("Subject"));
    m_subjectBox->setToolTip(tr("Subject, or the total of all subjects"));
    m_subjectBox->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_subjectBox->setMinimumContentsLength(8);
    m_subjectBox->addItem(tr("Total"), -1);
    for (int index = 0; index < m_database.subjects().count(); ++index)
        m_subjectBox->addItem(m_database.subjects().at(index), index);
    toolbar->addWidget(m_subjectBox);

    toolbar->addWidget(createIconLabel(toolbar, QStringLiteral("trends"), tr("View"),
                                      &m_metricIcon));
    m_metricIcon->setPixmap(loadIcon(QStringLiteral("score")).pixmap(QSize(18, 18)));
    m_metricBox = new QComboBox(toolbar);
    m_metricBox->setObjectName(QStringLiteral("metricBox"));
    m_metricBox->setAccessibleName(tr("Metric"));
    m_metricBox->setToolTip(tr("Show scores or ranks"));
    m_metricBox->addItem(tr("Score"), static_cast<int>(TrendMetric::Score));
    m_metricBox->addItem(tr("Rank"), static_cast<int>(TrendMetric::Rank));
    toolbar->addWidget(m_metricBox);

    // Preselect what the caller asked for, falling back to the first student
    // and the total score.
    int studentIndex = 0;
    if (!studentId.isEmpty()) {
        const int found = m_studentBox->findData(studentId);
        if (found >= 0)
            studentIndex = found;
    }
    if (m_studentBox->count() > 0)
        m_studentBox->setCurrentIndex(studentIndex);

    int subjectBoxIndex = 0;
    if (subjectIndex >= 0 && subjectIndex < m_database.subjects().count())
        subjectBoxIndex = m_subjectBox->findData(subjectIndex);
    if (subjectBoxIndex < 0)
        subjectBoxIndex = 0;
    m_subjectBox->setCurrentIndex(subjectBoxIndex);
    m_metricBox->setCurrentIndex(0);

    auto *splitter = new QSplitter(Qt::Vertical, this);
    splitter->setObjectName(QStringLiteral("trendSplitter"));
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(7);

    m_chart = new TrendChart(splitter);
    m_chart->setObjectName(QStringLiteral("trendChart"));
    m_chart->setMinimumHeight(160);

    m_history = new QTableWidget(splitter);
    m_history->setObjectName(QStringLiteral("trendHistory"));
    m_history->setAccessibleName(tr("Trend history"));
    m_history->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_history->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_history->setSelectionMode(QAbstractItemView::SingleSelection);
    m_history->setAlternatingRowColors(true);
    m_history->setShowGrid(true);
    m_history->setWordWrap(false);
    m_history->verticalHeader()->setVisible(false);
    m_history->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_history->setMinimumHeight(104);

    splitter->addWidget(m_chart);
    splitter->addWidget(m_history);
    splitter->setStretchFactor(0, 5);
    splitter->setStretchFactor(1, 4);
    splitter->setSizes(QList<int>() << 170 << 150);
    layout->addWidget(splitter, 1);

    connect(m_studentBox, &QComboBox::currentIndexChanged, this,
            [this](int) { refresh(); });
    connect(m_subjectBox, &QComboBox::currentIndexChanged, this,
            [this](int) { refresh(); });
    connect(m_metricBox, &QComboBox::currentIndexChanged, this,
            [this](int) { refresh(); });

    refresh();
}

void TrendViewer::refresh()
{
    const int studentIndex = m_studentBox->currentIndex();
    const int subjectIndex = m_subjectBox->currentData().toInt();
    const TrendMetric metric =
        m_metricBox->currentData().toInt() == static_cast<int>(TrendMetric::Rank)
            ? TrendMetric::Rank
            : TrendMetric::Score;

    m_metricIcon->setPixmap(
        loadIcon(metric == TrendMetric::Score ? QStringLiteral("score")
                                              : QStringLiteral("rank"))
            .pixmap(QSize(18, 18)));

    if (m_database.students().empty()) {
        m_chart->setEmptyMessage(tr("No students in this class."));
    } else if (m_database.exams().isEmpty()) {
        m_chart->setEmptyMessage(tr("No exams yet. Add exams and scores to see a trend."));
    } else if (m_database.subjects().isEmpty()) {
        m_chart->setEmptyMessage(tr("No subjects yet. Add subjects and scores to see a trend."));
    } else {
        m_chart->setEmptyMessage(tr("No data recorded for this selection yet."));
    }

    const TrendSeries series = buildTrend(m_database, studentIndex, subjectIndex, metric);
    m_chart->setSeries(series);
    updateHistory(series);

    emit selectionChanged(selectedStudentId(), selectedSubjectName());
}

QString TrendViewer::selectedStudentId() const
{
    if (m_studentBox == nullptr)
        return QString();
    return m_studentBox->currentData().toString();
}

QString TrendViewer::selectedSubjectName() const
{
    if (m_subjectBox == nullptr)
        return QString();
    const int index = m_subjectBox->currentData().toInt();
    if (index < 0 || index >= m_database.subjects().count())
        return QString();
    return m_database.subjects().at(index);
}

void TrendViewer::updateHistory(const TrendSeries &series)
{
    const TrendMetric metric = series.metric;
    const QString metricName = trendMetricName(metric);

    m_history->clearContents();
    m_history->setColumnCount(4);
    m_history->setHorizontalHeaderLabels(QStringList()
                                         << tr("Exam")
                                         << tr("Actual %1").arg(metricName)
                                         << tr("Target %1").arg(metricName)
                                         << tr("Change"));
    m_history->setRowCount(static_cast<int>(series.points.size()));

    const QColor muted(120, 128, 144);
    const QColor improved(47, 143, 123);
    const QColor declined(201, 101, 116);
    const QColor neutral(95, 105, 124);

    bool hasPrevious = false;
    double previousValue = 0.0;

    for (int row = 0; row < static_cast<int>(series.points.size()); ++row) {
        const TrendPoint &point = series.points[static_cast<std::size_t>(row)];
        const QString exam = series.examNames.value(row, tr("Exam %1").arg(row + 1));

        m_history->setItem(row, 0, readOnlyItem(exam));

        if (point.hasActual) {
            m_history->setItem(row, 1,
                               readOnlyItem(formatTrendValue(point.actual, metric)));
        } else {
            m_history->setItem(row, 1, readOnlyItem(QStringLiteral("-"), muted));
        }

        if (point.hasTarget) {
            m_history->setItem(row, 2,
                               readOnlyItem(formatTrendValue(point.target, metric)));
        } else {
            m_history->setItem(row, 2, readOnlyItem(QStringLiteral("-"), muted));
        }

        QString changeText = QStringLiteral("-");
        QColor changeColor = muted;
        if (point.hasActual && hasPrevious) {
            const TrendChange change = computeTrendChange(previousValue, point.actual, metric);
            changeText = formatTrendChange(change, metric);
            if (change.changed)
                changeColor = change.improved ? improved : declined;
            else
                changeColor = neutral;
        }
        m_history->setItem(row, 3, readOnlyItem(changeText, changeColor));

        if (point.hasActual) {
            previousValue = point.actual;
            hasPrevious = true;
        }
    }
}
