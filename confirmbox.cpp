#include "confirmbox.h"

#include "utils.h"

#include <QHBoxLayout>
#include <QLineEdit>
#include <QToolButton>

ConfirmBox::ConfirmBox(const QString &what, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Confirm"));

    auto *layout = new QHBoxLayout(this);

    edit = new QLineEdit(this);
    edit->setPlaceholderText(what);
    layout->addWidget(edit);
    connect(edit, &QLineEdit::returnPressed, this, &QDialog::accept);

    btn = new QToolButton(this);
    btn->setText(tr("Confirm"));
    btn->setIcon(loadIcon(QStringLiteral("confirm")));
    btn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    layout->addWidget(btn);
    connect(btn, &QToolButton::clicked, this, &QDialog::accept);
}

QString ConfirmBox::toConfirmInfo() const
{
    return edit->text();
}
