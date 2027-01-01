#include "editorpage.h"

#include "utils.h"

#include <QLineEdit>
#include <QMessageBox>
#include <QTableWidget>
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

EditorPage::EditorPage(Database &database, EditorKind kind, QWidget *parent)
    : QWidget(parent)
    , m_database(database)
    , m_kind(kind)
{
    auto *layout = new QVBoxLayout(this);

    m_toolbar = new QToolBar(this);
    m_toolbar->setMovable(false);
    m_toolbar->setFloatable(false);
    layout->addWidget(m_toolbar);

    m_nameEdit = new QLineEdit(this);
    m_nameEdit->setObjectName(QStringLiteral("nameEdit"));
    m_nameEdit->setPlaceholderText(tr("name"));
    m_toolbar->addWidget(m_nameEdit);
    connect(m_nameEdit, &QLineEdit::returnPressed, this, &EditorPage::submit);

    if (m_kind == EditorKind::AddStudent) {
        m_nameEdit->setToolTip(tr("Student name"));

        m_idEdit = new QLineEdit(this);
        m_idEdit->setObjectName(QStringLiteral("idEdit"));
        m_idEdit->setPlaceholderText(tr("id"));
        m_idEdit->setToolTip(tr("Student id, also used as the data file name"));
        m_toolbar->addWidget(m_idEdit);
        connect(m_idEdit, &QLineEdit::returnPressed, this, &EditorPage::submit);
    } else if (m_kind == EditorKind::AddExam) {
        m_nameEdit->setToolTip(tr("Exam name"));
    } else {
        m_nameEdit->setToolTip(tr("Subject name"));
    }

    m_confirmButton = new QToolButton(this);
    m_confirmButton->setObjectName(QStringLiteral("confirmButton"));
    m_confirmButton->setText(tr("Confirm"));
    m_confirmButton->setIcon(loadIcon(QStringLiteral("confirm")));
    m_confirmButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_confirmButton->setToolTip(tr("Add the record"));
    m_toolbar->addWidget(m_confirmButton);
    connect(m_confirmButton, &QToolButton::clicked, this, &EditorPage::submit);

    m_table = new QTableWidget(this);
    m_table->setObjectName(QStringLiteral("editorTable"));
    m_table->setToolTip(tr("Format: score,rank or score/target,rank/target. "
                           "Leave a cell empty to store no data."));

    switch (m_kind) {
    case EditorKind::AddStudent:
        // Rows are exams and columns are subjects for the new student.
        m_table->setRowCount(m_database.exams().count());
        m_table->setVerticalHeaderLabels(m_database.exams());
        m_table->setColumnCount(m_database.subjects().count());
        m_table->setHorizontalHeaderLabels(m_database.subjects());
        break;
    case EditorKind::AddExam:
        // Rows are subjects and columns are students for the new exam.
        m_table->setRowCount(m_database.subjects().count());
        m_table->setVerticalHeaderLabels(m_database.subjects());
        m_table->setColumnCount(static_cast<int>(m_database.students().size()));
        m_table->setHorizontalHeaderLabels(studentNames(m_database));
        break;
    case EditorKind::AddSubject:
        // Rows are exams and columns are students for the new subject.
        m_table->setRowCount(m_database.exams().count());
        m_table->setVerticalHeaderLabels(m_database.exams());
        m_table->setColumnCount(static_cast<int>(m_database.students().size()));
        m_table->setHorizontalHeaderLabels(studentNames(m_database));
        break;
    }

    createBlankTableItems(m_table);
    m_table->setAlternatingRowColors(true);
    layout->addWidget(m_table);
}

bool EditorPage::readTable(SubjectMatrix &matrix, QString *error) const
{
    const int rows = m_table->rowCount();
    const int columns = m_table->columnCount();
    matrix.assign(static_cast<std::size_t>(rows),
                  std::vector<Subject>(static_cast<std::size_t>(columns)));

    QStringList badCells;
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            const QTableWidgetItem *cell = m_table->item(row, column);
            const QString text = cell != nullptr ? cell->text() : QString();
            const std::optional<Subject> parsed = Subject::fromText(text);
            if (!parsed) {
                badCells << QStringLiteral("row:%1 column:%2").arg(row + 1).arg(column + 1);
                continue;
            }
            matrix[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)] = *parsed;
        }
    }

    if (badCells.isEmpty())
        return true;

    if (error != nullptr) {
        *error = QStringLiteral("Could not convert:\ncell: ") + badCells.join("\ncell: ");
    }
    return false;
}

void EditorPage::submit()
{
    SubjectMatrix grid;
    QString error;
    if (!readTable(grid, &error)) {
        QMessageBox::warning(this, tr("Error"), error);
        return;
    }

    bool added = false;
    QString message;
    switch (m_kind) {
    case EditorKind::AddStudent:
        added = m_database.addStudent(m_nameEdit->text(), m_idEdit->text(), grid, &error);
        message = tr("Student added");
        break;
    case EditorKind::AddExam: {
        // The grid is [subject][student]; the database wants [student][subject].
        SubjectMatrix byStudent(m_database.students().size(),
                                std::vector<Subject>(m_database.subjects().count()));
        for (int subject = 0; subject < m_table->rowCount(); ++subject) {
            for (int student = 0; student < m_table->columnCount(); ++student) {
                byStudent[static_cast<std::size_t>(student)][static_cast<std::size_t>(subject)] =
                    grid[static_cast<std::size_t>(subject)][static_cast<std::size_t>(student)];
            }
        }
        added = m_database.addExam(m_nameEdit->text(), byStudent, &error);
        message = tr("Exam added");
        break;
    }
    case EditorKind::AddSubject:
        added = m_database.addSubject(m_nameEdit->text(), grid, &error);
        message = tr("Subject added");
        break;
    }

    if (!added) {
        QMessageBox::warning(this, tr("Error"), error);
        return;
    }

    emit statusMessage(message);
    clearForm();
}

void EditorPage::clearForm()
{
    m_nameEdit->clear();
    if (m_idEdit != nullptr)
        m_idEdit->clear();
    for (int row = 0; row < m_table->rowCount(); ++row) {
        for (int column = 0; column < m_table->columnCount(); ++column) {
            if (QTableWidgetItem *cell = m_table->item(row, column))
                cell->setText(QString());
        }
    }
    m_nameEdit->setFocus();
}
