#ifndef EDITORPAGE_H
#define EDITORPAGE_H

#include <QWidget>

#include "database.h"

class QLineEdit;
class QTableWidget;
class QToolBar;
class QToolButton;

enum class EditorKind
{
    AddStudent,
    AddExam,
    AddSubject
};

// The add form shared by students, exams and subjects. The table is filled
// completely before the database is touched, so invalid input never creates a
// partially added record.
class EditorPage : public QWidget
{
    Q_OBJECT

public:
    EditorPage(Database &database, EditorKind kind, QWidget *parent = nullptr);

signals:
    void statusMessage(const QString &message);

private:
    void submit();
    void clearForm();
    bool readTable(SubjectMatrix &matrix, QString *error) const;

    Database &m_database;
    EditorKind m_kind;
    QTableWidget *m_table = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QLineEdit *m_idEdit = nullptr;
    QToolButton *m_confirmButton = nullptr;
    QToolBar *m_toolbar = nullptr;
};

#endif // EDITORPAGE_H
