#include "app/ui/windows/mainwindow.h"
#include <QApplication>
#include <QDate>
#include <QFont>
#include <QFontDatabase>
#include <QLockFile>
#include <QMessageBox>
#include <QStandardPaths>

int main(int argc, char *argv[])
{   
    qputenv("QT_QUICK_BACKEND", "software");
    QCoreApplication::setAttribute(Qt::AA_UseSoftwareOpenGL);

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

    const int uiFontId = QFontDatabase::addApplicationFont(":/fonts/segoeui.ttf");
    if (uiFontId >= 0)
    {
        const QStringList families = QFontDatabase::applicationFontFamilies(uiFontId);
        if (!families.isEmpty())
        {
            const QString uiFamily = families.constFirst();
            QFont::insertSubstitution(QStringLiteral("MS Shell Dlg"), uiFamily);
            QFont::insertSubstitution(QStringLiteral("MS Shell Dlg 2"), uiFamily);
            QFont::insertSubstitution(QStringLiteral("Segoe UI"), uiFamily);
            QFont font = a.font();
            font.setFamily(uiFamily);
            a.setFont(font);
        }
    }

    if(QDate::currentDate().year() < 2026)
    {
        QMessageBox::warning(nullptr, nullptr, "РќРµРІРµСЂРЅС‹Рµ РЅР°СЃС‚СЂРѕР№РєРё СЃРёСЃС‚РµРјРЅС‹С… С‡Р°СЃРѕРІ Рё РєР°Р»РµРЅРґР°СЂСЏ.",
                                            QMessageBox::Ok);
        return EXIT_SUCCESS;
    }

    app::ui::MainWindow w; 

    w.show();
    return a.exec();
}


