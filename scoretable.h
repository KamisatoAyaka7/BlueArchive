#ifndef SCORETABLE_H
#define SCORETABLE_H

#include <QList>
#include <QTableWidget>
#include <QTabWidget>
#include <QWidget>

#include "database.h"

class QToolButton;

enum class Perspective
{
    ByStudent,
    BySubject,
    ByExam
};

// One editable table of scores. The same cell always maps back to a
// (student, exam, subject) triple in the database, whichever perspective is
// used to display it.
class ScoreTable : public QTableWidget
{
    Q_OBJECT

public:
    ScoreTable(Database &database, Perspective perspective, int fixedIndex,
               QWidget *parent = nullptr);

    // Student index, subject index or exam index, depending on the perspective.
    int fixedIndex() const { return m_fixedIndex; }

private:
    struct Address
    {
        int student = -1;
        int exam = -1;
        int subject = -1;
    };

    Address addressFor(int row, int column) const;
    void populate();
    void handleCellChanged(int row, int column);

    Database &m_database;
    Perspective m_perspective;
    int m_fixedIndex;
};

// Tabs for one of the three original views, plus a chart button that opens the
// trend page for the selected student and subject.
class ScoreViewer : public QWidget
{
    Q_OBJECT

public:
    ScoreViewer(Database &database, Perspective perspective, QWidget *parent = nullptr);

signals:
    void trendRequested(const QString &studentId, int subjectIndex);

private:
    void openTrendForSelection();

    Database &m_database;
    Perspective m_perspective;
    QTabWidget *m_tabs = nullptr;
    QToolButton *m_trendButton = nullptr;
};

#endif // SCORETABLE_H
