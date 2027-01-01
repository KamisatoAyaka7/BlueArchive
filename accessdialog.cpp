#include "accessdialog.h"

#include "utils.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QLineEdit>
#include <QMessageBox>
#include <QToolButton>
#include <QVBoxLayout>

namespace
{
QString dataRootPath()
{
    return QDir::cleanPath(QCoreApplication::applicationDirPath()
                           + QStringLiteral("/data"));
}
}

QStringList AccessDialog::getClasses() const
{
    QStringList classes;
    const QDir dataDir(dataRootPath());
    const QFileInfoList entries = dataDir.entryInfoList(
        QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QFileInfo &entry : entries) {
        // Only list folders that actually look like a class; a stray directory
        // without basic.json would otherwise fail after login.
        if (QFileInfo::exists(QDir::cleanPath(entry.absoluteFilePath()
                                              + QStringLiteral("/basic.json")))) {
            classes << entry.fileName();
        }
    }
    return classes;
}

QString AccessDialog::toSelectedClass() const
{
    return classBox->currentText();
}

void AccessDialog::createNewClass(const QString &name)
{
    const QString cleanName = name.trimmed();
    static const QString forbidden = QStringLiteral("/\\:*?\"<>|");
    bool valid = !cleanName.isEmpty() && cleanName != QStringLiteral(".")
                 && cleanName != QStringLiteral("..") && cleanName == name;
    if (valid) {
        for (const QChar character : cleanName) {
            if (character.unicode() < 0x20 || forbidden.contains(character)) {
                valid = false;
                break;
            }
        }
    }

    const QString folderPath = QDir::cleanPath(dataRootPath() + QLatin1Char('/')
                                               + cleanName);
    QDir dir;
    if (!valid || dir.exists(folderPath)) {
        QMessageBox::warning(this, tr("Error"), tr("Could not create"));
        return;
    }

    if (!dir.mkpath(folderPath)) {
        QMessageBox::warning(this, tr("Error"), tr("Could not create"));
        return;
    }

    QFile basic(QDir::cleanPath(folderPath + QStringLiteral("/basic.json")));
    if (!basic.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        QMessageBox::warning(this, tr("Error"), tr("Could not create"));
        return;
    }
    basic.write("{\"subjects\":[],\"exams\":[]}");
    basic.close();

    if (!dir.mkdir(QDir::cleanPath(folderPath + QStringLiteral("/students_data")))) {
        QMessageBox::warning(this, tr("Error"), tr("Could not create"));
        return;
    }

    classBox->addItem(cleanName);
    classBox->setCurrentIndex(classBox->count() - 1);
}

void AccessDialog::onSelectBtnClicked()
{
    if (classBox->currentText().isEmpty()) {
        QMessageBox::information(this, tr("Information"), tr("Please select a class"));
        return;
    }
    accept();
}

AccessDialog::AccessDialog(QWidget *parent)
    : QDialog(parent)
{
    setFont(QFont(QStringLiteral("Monospace"), 12, 1));
    setWindowIcon(QIcon(QStringLiteral(":/logo.ico")));

    auto *layout = new QVBoxLayout(this);

    auto *selectLayout = new QHBoxLayout();
    classBox = new QComboBox(this);
    classBox->addItems(getClasses());
    selectLayout->addWidget(classBox);

    selectBtn = new QToolButton(this);
    selectBtn->setText(tr("Login"));
    selectBtn->setIcon(loadIcon(QStringLiteral("login")));
    selectBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    selectLayout->addWidget(selectBtn);
    layout->addLayout(selectLayout);

    auto *createLayout = new QHBoxLayout();
    createEdit = new QLineEdit(this);
    createEdit->setPlaceholderText(tr("new class name"));
    createLayout->addWidget(createEdit);

    createBtn = new QToolButton(this);
    createBtn->setText(tr("Create"));
    createBtn->setIcon(loadIcon(QStringLiteral("create")));
    createBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    createLayout->addWidget(createBtn);
    layout->addLayout(createLayout);

    connect(selectBtn, &QToolButton::clicked, this, &AccessDialog::onSelectBtnClicked);
    connect(createEdit, &QLineEdit::returnPressed, this,
            [this]() { createNewClass(createEdit->text()); });
    connect(createBtn, &QToolButton::clicked, this,
            [this]() { createNewClass(createEdit->text()); });
}
