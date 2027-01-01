#include "mainwindow.h"

#include "confirmbox.h"
#include "editorpage.h"
#include "scoretable.h"
#include "trendviewer.h"
#include "utils.h"

#include <QAction>
#include <QBrush>
#include <QCloseEvent>
#include <QFont>
#include <QIcon>
#include <QMenu>
#include <QMessageBox>
#include <QPalette>
#include <QShortcut>
#include <QStatusBar>
#include <QTextBrowser>
#include <QToolBar>
#include <QToolButton>

namespace
{
QAction *addMenuAction(QMenu *menu, QWidget *owner, const QString &text,
                       const QString &iconName, const QString &objectName)
{
    auto *action = new QAction(loadIcon(iconName), text, owner);
    action->setObjectName(objectName);
    menu->addAction(action);
    return action;
}

void addMenuButton(QToolBar *toolbar, QWidget *owner, const QString &text,
                   const QString &iconName, QMenu *menu)
{
    auto *button = new QToolButton(owner);
    button->setText(text);
    button->setIcon(loadIcon(iconName));
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setPopupMode(QToolButton::InstantPopup);
    button->setMenu(menu);
    toolbar->addWidget(button);
}
}

MainWindow::MainWindow(const QString &dataPath, QWidget *parent)
    : QMainWindow(parent)
    , m_database(dataPath)
{
    m_background.load(appDataFilePath(QStringLiteral("bg.png")));

    QString error;
    QStringList warnings;
    if (!m_database.readAll(&error, &warnings)) {
        const QString detail = error.isEmpty() ? tr("Could not init")
                                               : tr("Could not init:\n%1").arg(error);
        QMessageBox::warning(this, tr("Error"), detail);
        return;
    }

    m_valid = true;
    setWindowIcon(QIcon(QStringLiteral(":/logo.ico")));
    setFont(QFont(QStringLiteral("Monospace"), 12, 1));
    createMenuToolBar();
    createStatusBar();
    bindShortCuts();
    resize(800, 450);

    if (!warnings.isEmpty())
        showLoadWarnings(warnings);
}

MainWindow::~MainWindow() = default;

void MainWindow::createMenuToolBar()
{
    QToolBar *toolbar = addToolBar(QStringLiteral("Menu"));
    toolbar->setObjectName(QStringLiteral("mainToolBar"));
    toolbar->setMovable(false);
    toolbar->setIconSize(QSize(22, 22));

    // File ---------------------------------------------------------------
    {
        QMenu *fileMenu = new QMenu(QStringLiteral("file"), this);

        QAction *readAction = addMenuAction(fileMenu, this, tr("Read"),
                                            QStringLiteral("read"),
                                            QStringLiteral("actionRead"));
        connect(readAction, &QAction::triggered, this, &MainWindow::readData);

        QAction *saveAction = addMenuAction(fileMenu, this, tr("Save"),
                                            QStringLiteral("save"),
                                            QStringLiteral("actionSave"));
        connect(saveAction, &QAction::triggered, this, [this]() { saveData(); });

        fileMenu->addSeparator();
        QAction *exitAction = addMenuAction(fileMenu, this, tr("Exit"),
                                            QStringLiteral("exit"),
                                            QStringLiteral("actionExit"));
        connect(exitAction, &QAction::triggered, this, [this]() { close(); });

        addMenuButton(toolbar, this, tr("File"), QStringLiteral("file"), fileMenu);
    }

    // View ---------------------------------------------------------------
    {
        QMenu *viewMenu = new QMenu(QStringLiteral("view"), this);

        QAction *viewStudents = addMenuAction(viewMenu, this, tr("ViewStudents"),
                                              QStringLiteral("view_students"),
                                              QStringLiteral("actionViewStudents"));
        connect(viewStudents, &QAction::triggered, this,
                [this]() { openPage(Page::Students); });

        QAction *viewExams = addMenuAction(viewMenu, this, tr("ViewExams"),
                                           QStringLiteral("view_exams"),
                                           QStringLiteral("actionViewExams"));
        connect(viewExams, &QAction::triggered, this,
                [this]() { openPage(Page::Exams); });

        QAction *viewSubjects = addMenuAction(viewMenu, this, tr("ViewSubjects"),
                                              QStringLiteral("view_subjects"),
                                              QStringLiteral("actionViewSubjects"));
        connect(viewSubjects, &QAction::triggered, this,
                [this]() { openPage(Page::Subjects); });

        QAction *viewTrends = addMenuAction(viewMenu, this, tr("ViewTrends"),
                                            QStringLiteral("trends"),
                                            QStringLiteral("actionViewTrends"));
        connect(viewTrends, &QAction::triggered, this, [this]() { openTrends(); });

        viewMenu->addSeparator();
        QAction *closeAll = addMenuAction(viewMenu, this, tr("CloseAll"),
                                          QStringLiteral("close"),
                                          QStringLiteral("actionCloseAll"));
        connect(closeAll, &QAction::triggered, this, [this]() {
            m_page = Page::None;
            setPage(nullptr);
        });

        addMenuButton(toolbar, this, tr("View"), QStringLiteral("view"), viewMenu);
    }

    // Edit ---------------------------------------------------------------
    {
        QMenu *editMenu = new QMenu(QStringLiteral("edit"), this);

        QAction *addStudentAction = addMenuAction(editMenu, this, tr("AddStudent"),
                                                  QStringLiteral("add_student"),
                                                  QStringLiteral("actionAddStudent"));
        connect(addStudentAction, &QAction::triggered, this,
                [this]() { openPage(Page::AddStudent); });

        QAction *deleteStudentAction = addMenuAction(editMenu, this, tr("DeleteStudent"),
                                                     QStringLiteral("delete_student"),
                                                     QStringLiteral("actionDeleteStudent"));
        connect(deleteStudentAction, &QAction::triggered, this,
                &MainWindow::deleteStudent);
        editMenu->addSeparator();

        QAction *addExamAction = addMenuAction(editMenu, this, tr("AddExam"),
                                               QStringLiteral("add_exam"),
                                               QStringLiteral("actionAddExam"));
        connect(addExamAction, &QAction::triggered, this,
                [this]() { openPage(Page::AddExam); });

        QAction *deleteExamAction = addMenuAction(editMenu, this, tr("DeleteExam"),
                                                  QStringLiteral("delete_exam"),
                                                  QStringLiteral("actionDeleteExam"));
        connect(deleteExamAction, &QAction::triggered, this, &MainWindow::deleteExam);
        editMenu->addSeparator();

        QAction *addSubjectAction = addMenuAction(editMenu, this, tr("AddSubject"),
                                                  QStringLiteral("add_subject"),
                                                  QStringLiteral("actionAddSubject"));
        connect(addSubjectAction, &QAction::triggered, this,
                [this]() { openPage(Page::AddSubject); });

        QAction *deleteSubjectAction = addMenuAction(editMenu, this, tr("DeleteSubject"),
                                                     QStringLiteral("delete_subject"),
                                                     QStringLiteral("actionDeleteSubject"));
        connect(deleteSubjectAction, &QAction::triggered, this,
                &MainWindow::deleteSubject);

        addMenuButton(toolbar, this, tr("Edit"), QStringLiteral("edit"), editMenu);
    }

    // About --------------------------------------------------------------
    {
        QMenu *aboutMenu = new QMenu(QStringLiteral("about"), this);

        QAction *aboutAction = addMenuAction(aboutMenu, this, tr("About"),
                                             QStringLiteral("about"),
                                             QStringLiteral("actionAbout"));
        connect(aboutAction, &QAction::triggered, this,
                [this]() { openPage(Page::About); });

        QAction *helpAction = addMenuAction(aboutMenu, this, tr("Help"),
                                            QStringLiteral("help"),
                                            QStringLiteral("actionHelp"));
        connect(helpAction, &QAction::triggered, this,
                [this]() { openPage(Page::Help); });

        addMenuButton(toolbar, this, tr("About"), QStringLiteral("about"), aboutMenu);
    }

    // Direct shortcut to the new trend view.
    toolbar->addSeparator();
    auto *trendButton = new QToolButton(this);
    trendButton->setObjectName(QStringLiteral("trendButton"));
    trendButton->setText(tr("Trends"));
    trendButton->setIcon(loadIcon(QStringLiteral("trends")));
    trendButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    trendButton->setToolTip(tr("View score and rank changes"));
    connect(trendButton, &QToolButton::clicked, this, [this]() { openTrends(); });
    toolbar->addWidget(trendButton);
}

void MainWindow::createStatusBar()
{
    statusBar()->showMessage(tr("Ready"), 2000);
    statusBar()->setSizeGripEnabled(false);
}

void MainWindow::bindShortCuts()
{
    auto *saveShortCut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+s")), this);
    connect(saveShortCut, &QShortcut::activated, this, [this]() { saveData(); });

    auto *readShortCut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+r")), this);
    connect(readShortCut, &QShortcut::activated, this, &MainWindow::readData);

    auto *helpShortCut = new QShortcut(QKeySequence(QStringLiteral("F1")), this);
    connect(helpShortCut, &QShortcut::activated, this,
            [this]() { openPage(Page::Help); });
}

void MainWindow::applyBackground()
{
    if (m_background.isNull())
        return;
    QPalette palette = this->palette();
    palette.setBrush(QPalette::Window,
                     QBrush(m_background.scaled(this->size(), Qt::IgnoreAspectRatio,
                                               Qt::SmoothTransformation)));
    setPalette(palette);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    applyBackground();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!m_valid) {
        QMainWindow::closeEvent(event);
        return;
    }

    QString error;
    if (!m_database.writeAll(&error)) {
        const QMessageBox::StandardButton answer = QMessageBox::question(
            this, tr("Error"),
            tr("Could not save data:\n%1\n\nClose anyway?").arg(error),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }
    QMainWindow::closeEvent(event);
}

bool MainWindow::saveData()
{
    QString error;
    if (!m_database.writeAll(&error)) {
        QMessageBox::warning(this, tr("Error"),
                             tr("Could not save data:\n%1").arg(error));
        statusBar()->showMessage(tr("Save failed"), 3000);
        return false;
    }
    statusBar()->showMessage(tr("Saved successfully"), 2000);
    return true;
}

void MainWindow::readData()
{
    if (m_database.isDirty()) {
        const QMessageBox::StandardButton answer = QMessageBox::question(
            this, tr("Reload"), tr("Reload from disk and discard unsaved changes?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes)
            return;
    }

    QString error;
    QStringList warnings;
    if (!m_database.readAll(&error, &warnings)) {
        QMessageBox::warning(this, tr("Error"),
                             tr("Could not load data:\n%1").arg(error));
        return;
    }
    statusBar()->showMessage(tr("Loaded successfully"), 2000);
    refreshCurrentPage();
    if (!warnings.isEmpty())
        showLoadWarnings(warnings);
}

void MainWindow::showLoadWarnings(const QStringList &warnings)
{
    if (warnings.isEmpty())
        return;

    const int limit = 12;
    const QStringList shown = warnings.mid(0, limit);
    QString text = tr("Some legacy data was repaired while loading:\n\n%1")
                       .arg(shown.join(QLatin1Char('\n')));
    if (warnings.size() > shown.size()) {
        text += tr("\n... and %1 more").arg(warnings.size() - shown.size());
    }
    text += tr("\n\nThe repaired data is kept in memory and will be written when you "
               "save or close the window.");
    QMessageBox::information(this, tr("Data repaired"), text);
}

void MainWindow::setPage(QWidget *page)
{
    if (QWidget *previous = takeCentralWidget())
        previous->deleteLater();
    if (page != nullptr) {
        setCentralWidget(page);
        page->show();
    }
}

void MainWindow::openPage(Page page)
{
    m_page = page;
    switch (page) {
    case Page::None:
        setPage(nullptr);
        break;
    case Page::Students: {
        auto *viewer = new ScoreViewer(m_database, Perspective::ByStudent, this);
        connect(viewer, &ScoreViewer::trendRequested, this,
                [this](const QString &id, int subjectIndex) {
                    openTrendsFor(id, subjectIndex);
                });
        setPage(viewer);
        break;
    }
    case Page::Subjects: {
        auto *viewer = new ScoreViewer(m_database, Perspective::BySubject, this);
        connect(viewer, &ScoreViewer::trendRequested, this,
                [this](const QString &id, int subjectIndex) {
                    openTrendsFor(id, subjectIndex);
                });
        setPage(viewer);
        break;
    }
    case Page::Exams: {
        auto *viewer = new ScoreViewer(m_database, Perspective::ByExam, this);
        connect(viewer, &ScoreViewer::trendRequested, this,
                [this](const QString &id, int subjectIndex) {
                    openTrendsFor(id, subjectIndex);
                });
        setPage(viewer);
        break;
    }
    case Page::AddStudent:
    case Page::AddExam:
    case Page::AddSubject: {
        EditorKind kind = EditorKind::AddStudent;
        if (page == Page::AddExam)
            kind = EditorKind::AddExam;
        else if (page == Page::AddSubject)
            kind = EditorKind::AddSubject;
        auto *editor = new EditorPage(m_database, kind, this);
        connect(editor, &EditorPage::statusMessage, this, [this](const QString &message) {
            statusBar()->showMessage(message, 2000);
        });
        setPage(editor);
        break;
    }
    case Page::Trend: {
        int subjectIndex = -1;
        if (!m_trendSubjectName.isEmpty()) {
            const int found = m_database.subjects().indexOf(m_trendSubjectName);
            if (found >= 0)
                subjectIndex = found;
            else
                m_trendSubjectName.clear();
        }
        auto *viewer = new TrendViewer(m_database, m_trendStudentId, subjectIndex, this);
        m_trendStudentId = viewer->selectedStudentId();
        m_trendSubjectName = viewer->selectedSubjectName();
        connect(viewer, &TrendViewer::selectionChanged, this,
                [this](const QString &studentId, const QString &subjectName) {
                    m_trendStudentId = studentId;
                    m_trendSubjectName = subjectName;
                });
        setPage(viewer);
        break;
    }
    case Page::About: {
        auto *browser = new QTextBrowser(this);
        browser->setObjectName(QStringLiteral("aboutBrowser"));
        browser->setText(readTextFile(appDataFilePath(QStringLiteral("about.txt"))));
        setPage(browser);
        break;
    }
    case Page::Help: {
        auto *browser = new QTextBrowser(this);
        browser->setObjectName(QStringLiteral("helpBrowser"));
        browser->setText(readTextFile(appDataFilePath(QStringLiteral("help.txt"))));
        setPage(browser);
        break;
    }
    }
}

void MainWindow::refreshCurrentPage()
{
    if (m_page == Page::None || m_page == Page::About || m_page == Page::Help)
        return;
    openPage(m_page);
}

void MainWindow::openTrends()
{
    openPage(Page::Trend);
}

void MainWindow::openTrendsFor(const QString &studentId, int subjectIndex)
{
    m_trendStudentId = studentId;
    m_trendSubjectName =
        (subjectIndex >= 0 && subjectIndex < m_database.subjects().count())
            ? m_database.subjects().at(subjectIndex)
            : QString();
    openPage(Page::Trend);
}

void MainWindow::deleteStudent()
{
    ConfirmBox box(tr("Enter student's id"), this);
    if (box.exec() != QDialog::Accepted)
        return;

    const QString id = box.toConfirmInfo().trimmed();
    if (id.isEmpty()) {
        QMessageBox::warning(this, tr("Error"), tr("Student's id can't be empty"));
        return;
    }
    if (!m_database.deleteStudent(id)) {
        QMessageBox::warning(this, tr("Error"),
                             tr("No student with id \"%1\"").arg(id));
        return;
    }
    statusBar()->showMessage(tr("Student deleted"), 2000);
    refreshCurrentPage();
}

void MainWindow::deleteExam()
{
    ConfirmBox box(tr("Enter Exam name"), this);
    if (box.exec() != QDialog::Accepted)
        return;

    const QString name = box.toConfirmInfo().trimmed();
    if (name.isEmpty()) {
        QMessageBox::warning(this, tr("Error"), tr("Exam name can't be empty"));
        return;
    }
    if (!m_database.deleteExam(name)) {
        QMessageBox::warning(this, tr("Error"),
                             tr("No exam with name \"%1\"").arg(name));
        return;
    }
    statusBar()->showMessage(tr("Exam deleted"), 2000);
    refreshCurrentPage();
}

void MainWindow::deleteSubject()
{
    ConfirmBox box(tr("Enter Subject name"), this);
    if (box.exec() != QDialog::Accepted)
        return;

    const QString name = box.toConfirmInfo().trimmed();
    if (name.isEmpty()) {
        QMessageBox::warning(this, tr("Error"), tr("Subject name can't be empty"));
        return;
    }
    if (!m_database.deleteSubject(name)) {
        QMessageBox::warning(this, tr("Error"),
                             tr("No subject with name \"%1\"").arg(name));
        return;
    }
    statusBar()->showMessage(tr("Subject deleted"), 2000);
    refreshCurrentPage();
}
