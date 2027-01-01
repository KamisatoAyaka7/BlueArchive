#ifndef ACCESSDIALOG_H
#define ACCESSDIALOG_H

#include <QDialog>
#include <QStringList>

class QComboBox;
class QLineEdit;
class QToolButton;

class AccessDialog : public QDialog
{
    Q_OBJECT

public:
    explicit AccessDialog(QWidget *parent = nullptr);

    QStringList getClasses() const;
    QString toSelectedClass() const;

private:
    void onSelectBtnClicked();
    void createNewClass(const QString &name);

    QComboBox *classBox = nullptr;
    QToolButton *selectBtn = nullptr;
    QToolButton *createBtn = nullptr;
    QLineEdit *createEdit = nullptr;
};

#endif // ACCESSDIALOG_H
