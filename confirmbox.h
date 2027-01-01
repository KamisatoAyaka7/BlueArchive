#ifndef CONFIRMBOX_H
#define CONFIRMBOX_H

#include <QDialog>

class QLineEdit;
class QToolButton;

class ConfirmBox : public QDialog
{
    Q_OBJECT

public:
    explicit ConfirmBox(const QString &what, QWidget *parent = nullptr);

    QString toConfirmInfo() const;

private:
    QLineEdit *edit = nullptr;
    QToolButton *btn = nullptr;
};

#endif // CONFIRMBOX_H
