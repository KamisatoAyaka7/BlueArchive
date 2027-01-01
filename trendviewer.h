#ifndef TRENDVIEWER_H
#define TRENDVIEWER_H

#include <QWidget>

#include "database.h"
#include "trenddata.h"

class QComboBox;
class QLabel;
class QTableWidget;
class QToolBar;
class TrendChart;

// Interactive trend page: pick a student, a subject (or Total) and Score or
// Rank. The chart and the history table always show the same selection.
class TrendViewer : public QWidget
{
    Q_OBJECT

public:
    TrendViewer(Database &database, const QString &studentId = QString(),
                int subjectIndex = -1, QWidget *parent = nullptr);

    QString selectedStudentId() const;
    QString selectedSubjectName() const;

signals:
    void selectionChanged(const QString &studentId, const QString &subjectName);

private:
    void refresh();
    void updateHistory(const TrendSeries &series);

    Database &m_database;
    QComboBox *m_studentBox = nullptr;
    QComboBox *m_subjectBox = nullptr;
    QComboBox *m_metricBox = nullptr;
    QLabel *m_metricIcon = nullptr;
    TrendChart *m_chart = nullptr;
    QTableWidget *m_history = nullptr;
};

#endif // TRENDVIEWER_H
