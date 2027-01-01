#include "scoretable.h"

#include "utils.h"

#include <QAbstractItemView>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>

namespace
{
QStringList studentNames(const Database &database)
{
    QStringList names;
    for (const Student &student : database.students())
        names << student.name;
    return names;
}
}

ScoreTable::ScoreTable(Database &database, Perspective perspective, int fixedIndex,
                       QWidget *parent)
    : QTableWidget(parent)
    , m_database(database)
    , m_perspective(perspective)
    , m_fixedIndex(fixedIndex)
{
    setEditTriggers(QAbstractItemView::AllEditTriggers);

    switch (m_perspective) {
    case Perspective::ByStudent:
        setRowCount(m_database.exams().count());
        setVerticalHeaderLabels(m_database.exams());
        setColumnCount(m_database.subjects().count());
        setHorizontalHeaderLabels(m_database.subjects());
        break;
    case Perspective::BySubject:
        setRowCount(m_database.exams().count());
        setVerticalHeaderLabels(m_database.exams());
        setColumnCount(static_cast<int>(m_database.students().size()));
        setHorizontalHeaderLabels(studentNames(m_database));
        break;
    case Perspective::ByExam:
        setRowCount(m_database.subjects().count());
        setVerticalHeaderLabels(m_database.subjects());
        setColumnCount(static_cast<int>(m_database.students().size()));
        setHorizontalHeaderLabels(studentNames(m_database));
        break;
    }

    populate();

    connect(this, &QTableWidget::cellChanged, this,
            [this](int row, int column) { handleCellChanged(row, column); });
}

ScoreTable::Address ScoreTable::addressFor(int row, int column) const
{
    switch (m_perspective) {
    case Perspective::ByStudent:
        return {m_fixedIndex, row, column};
    case Perspective::BySubject:
        return {column, row, m_fixedIndex};
    case Perspective::ByExam:
        return {column, m_fixedIndex, row};
    }
    return {};
}

void ScoreTable::populate()
{
    for (int row = 0; row < rowCount(); ++row) {
        for (int column = 0; column < columnCount(); ++column) {
            const Address address = addressFor(row, column);
            const Subject *subject = m_database.cell(address.student, address.exam,
                                                     address.subject);
            auto *item = new QTableWidgetItem();
            if (subject != nullptr) {
                item->setText(subject->toText());
                applyScoreColor(item, *subject);
            }
            setItem(row, column, item);
        }
    }
}

void ScoreTable::handleCellChanged(int row, int column)
{
    QTableWidgetItem *changed = item(row, column);
    if (changed == nullptr)
        return;

    const Address address = addressFor(row, column);
    const Subject *current = m_database.cell(address.student, address.exam, address.subject);
    if (current == nullptr)
        return;

    if (changed->text() == current->toText())
        return;

    const std::optional<Subject> parsed = Subject::fromText(changed->text());
    if (!parsed) {
        {
            const QSignalBlocker blocker(this);
            changed->setText(current->toText());
            applyScoreColor(changed, *current);
        }
        QMessageBox::warning(this, tr("Error"),
                             tr("Could not convert.\nUse \"score,rank\" or "
                                "\"score/target,rank/target\"."));
        return;
    }

    if (!m_database.setCell(address.student, address.exam, address.subject, *parsed))
        return;

    // Normalise formatting ("1.50" -> "1.5") without re-entering this slot.
    if (changed->text() != parsed->toText()) {
        const QSignalBlocker blocker(this);
        changed->setText(parsed->toText());
    }
    applyScoreColor(changed, *parsed);
}

ScoreViewer::ScoreViewer(Database &database, Perspective perspective, QWidget *parent)
    : QWidget(parent)
    , m_database(database)
    , m_perspective(perspective)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto *toolbar = new QToolBar(this);
    toolbar->setMovable(false);
    toolbar->setFloatable(false);

    m_trendButton = new QToolButton(this);
    m_trendButton->setText(tr("Trend"));
    m_trendButton->setIcon(loadIcon(QStringLiteral("trends")));
    m_trendButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_trendButton->setToolTip(
        tr("View score and rank changes for the selected student"));
    m_trendButton->setEnabled(!m_database.students().empty());
    toolbar->addWidget(m_trendButton);
    layout->addWidget(toolbar);

    m_tabs = new QTabWidget(this);
    m_tabs->setMovable(true);

    switch (m_perspective) {
    case Perspective::ByStudent:
        for (std::size_t index = 0; index < m_database.students().size(); ++index) {
            const Student &student = m_database.students()[index];
            auto *table = new ScoreTable(m_database, m_perspective,
                                         static_cast<int>(index), m_tabs);
            const int tabIndex = m_tabs->addTab(table, student.name);
            m_tabs->setTabToolTip(tabIndex, student.id);
        }
        break;
    case Perspective::BySubject:
        for (int index = 0; index < m_database.subjects().count(); ++index) {
            auto *table = new ScoreTable(m_database, m_perspective, index, m_tabs);
            m_tabs->addTab(table, m_database.subjects().at(index));
        }
        break;
    case Perspective::ByExam:
        for (int index = 0; index < m_database.exams().count(); ++index) {
            auto *table = new ScoreTable(m_database, m_perspective, index, m_tabs);
            m_tabs->addTab(table, m_database.exams().at(index));
        }
        break;
    }

    layout->addWidget(m_tabs);

    connect(m_trendButton, &QToolButton::clicked, this, &ScoreViewer::openTrendForSelection);
}

void ScoreViewer::openTrendForSelection()
{
    if (m_database.students().empty())
        return;

    int studentIndex = 0;
    int subjectIndex = -1;

    auto *table = qobject_cast<ScoreTable *>(m_tabs->currentWidget());
    if (table != nullptr) {
        const int row = table->currentRow();
        const int column = table->currentColumn();
        switch (m_perspective) {
        case Perspective::ByStudent:
            // The tab identifies the student; a selected cell identifies the subject.
            studentIndex = table->fixedIndex();
            if (column >= 0)
                subjectIndex = column;
            break;
        case Perspective::BySubject:
            // The tab identifies the subject; the column identifies the student.
            subjectIndex = table->fixedIndex();
            if (column >= 0)
                studentIndex = column;
            break;
        case Perspective::ByExam:
            // The selected cell identifies both the student and the subject.
            if (column >= 0)
                studentIndex = column;
            if (row >= 0)
                subjectIndex = row;
            break;
        }
    }

    studentIndex = qBound(0, studentIndex, static_cast<int>(m_database.students().size()) - 1);
    if (subjectIndex < 0 || subjectIndex >= m_database.subjects().count())
        subjectIndex = -1;

    emit trendRequested(m_database.students()[static_cast<std::size_t>(studentIndex)].id,
                        subjectIndex);
}
