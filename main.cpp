#include "accessdialog.h"
#include "mainwindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    AccessDialog access;
    if (access.exec() != QDialog::Accepted)
        return 0;

    const QString mainPath = QDir::cleanPath(QCoreApplication::applicationDirPath()
                                             + QStringLiteral("/data/")
                                             + access.toSelectedClass());
    MainWindow window(mainPath);
    if (!window.isValid())
        return 1;

    window.setWindowOpacity(0.9);
    window.show();
    return app.exec();
}
