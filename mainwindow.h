#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QPixmap>
#include <QMainWindow>

#include "database.h"

class QAction;
class QMenu;
class QToolBar;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(const QString &dataPath, QWidget *parent = nullptr);
    ~MainWindow() override;

    bool isValid() const { return m_valid; }

protected:
    void resizeEvent(QResizeEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private:
    enum class Page
    {
        None,
        Students,
        Subjects,
        Exams,
        AddStudent,
        AddExam,
        AddSubject,
        Trend,
        About,
        Help
    };

    void createMenuToolBar();
    void createStatusBar();
    void bindShortCuts();
    void applyBackground();

    bool saveData();
    void readData();
    void showLoadWarnings(const QStringList &warnings);
    void openPage(Page page);
    void refreshCurrentPage();
    void setPage(QWidget *page);

    void openTrends();
    void openTrendsFor(const QString &studentId, int subjectIndex);

    void deleteStudent();
    void deleteExam();
    void deleteSubject();

    Database m_database;
    QPixmap m_background;
    Page m_page = Page::None;
    QString m_trendStudentId;
    QString m_trendSubjectName;
    bool m_valid = false;
};

#endif // MAINWINDOW_H
