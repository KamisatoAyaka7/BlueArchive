#include "utils.h"

#include "student.h"

#include <QBrush>
#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTableWidget>
#include <QTableWidgetItem>

QIcon loadIcon(const QString &name)
{
    return QIcon(QStringLiteral(":/icons/%1.svg").arg(name));
}

void applyScoreColor(QTableWidgetItem *item, const Subject &subject)
{
    if (item == nullptr)
        return;

    // Kept from the original interface: SSR, SR and R marks are the pastel
    // reminders that a target exists and was missed.
    static const QBrush ssr(QColor(200, 200, 255));
    static const QBrush sr(QColor(255, 255, 170));
    static const QBrush r(QColor(170, 255, 255));
    static const QBrush none(QColor(255, 255, 255));

    item->setBackground(none);
    if (!subject.hasGoal())
        return;

    if (subject.goalRank() < subject.realRank()) {
        item->setBackground(sr);
        if (subject.goalScore() > subject.realScore())
            item->setBackground(ssr);
    } else if (subject.goalScore() > subject.realScore()) {
        item->setBackground(r);
    }
}

void createBlankTableItems(QTableWidget *table)
{
    for (int row = 0; row < table->rowCount(); ++row) {
        for (int column = 0; column < table->columnCount(); ++column)
            table->setItem(row, column, new QTableWidgetItem());
    }
}

QString readTextFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(file.readAll());
}

QString appDataFilePath(const QString &relativePath)
{
    return QDir::cleanPath(QCoreApplication::applicationDirPath()
                           + QStringLiteral("/data/") + relativePath);
}
