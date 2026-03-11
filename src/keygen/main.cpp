#include "mainwindow.h"

#include <QApplication>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("SGITEm"));
    QApplication::setApplicationName(QStringLiteral("KeyGen"));
    QApplication::setStyle(QStringLiteral("fusion"));

    app::keygen::MainWindow window;
    window.show();
    return app.exec();
}
