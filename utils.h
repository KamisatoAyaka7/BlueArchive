#ifndef UTILS_H
#define UTILS_H

#include <QIcon>
#include <QString>

class QTableWidget;
class QTableWidgetItem;
class Subject;

// Icons live in the Qt resource system under :/icons/<name>.svg.
QIcon loadIcon(const QString &name);

// Applies the original SSR / SR / R highlight palette to a score cell.
void applyScoreColor(QTableWidgetItem *item, const Subject &subject);

// Replaces every cell in an existing table with a blank, editable item.
void createBlankTableItems(QTableWidget *table);

QString readTextFile(const QString &filePath);

// Resolves a file inside the application's top-level data folder.
QString appDataFilePath(const QString &relativePath);

#endif // UTILS_H
