#include "app/ui/mainwindow.h"
#include <QLockFile>
#include <QStandardPaths>

int main(int argc, char *argv[])
{   
    const QString lockDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    QLockFile lockFile(lockDir + "/cSGITEM.lock");
    lockFile.setStaleLockTime(30 * 1000);
    if (!lockFile.tryLock())
    {
        const bool recovered = lockFile.removeStaleLockFile() && lockFile.tryLock();
        if (!recovered)
            return EXIT_SUCCESS;
    }

 //   QStringList paths = QCoreApplication::libraryPaths();

  //  paths.append(".");
  //  paths.append("imageformats");
  //  paths.append("platforms2");
  //  paths.append("sqldrivers");
  //  QCoreApplication::setLibraryPaths(paths);

    QApplication a(argc, argv);
    QApplication::setStyle("fusion");

    if(QDate::currentDate().year() < 2021)
    {
        QMessageBox::warning(nullptr, nullptr, "Неверные настройки системных часов и календаря.",
                                            QMessageBox::Ok);
        return EXIT_SUCCESS;
    }

    app::ui::MainWindow w; 

    w.show();
    return a.exec();
}

