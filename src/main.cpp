#include "app/ui/windows/mainwindow.h"
#include "app/core/activate.h"
#include "app/orchestration/singleinstanceservice.h"

#include <QApplication>
#include <QFont>
#include <QFontDatabase>

int main(int argc, char *argv[])
{
    qputenv("QT_QUICK_BACKEND", "software");
    QCoreApplication::setAttribute(Qt::AA_UseSoftwareOpenGL);

    QApplication a(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("SGITEm"));
    QApplication::setApplicationName(QStringLiteral("SGITEM"));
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

    app::core::Activate activate;
    app::ui::MainWindow w(activate);
    app::orchestration::SingleInstanceService singleInstanceService;
    const auto startupResult = singleInstanceService.Initialize(&w);
    if (startupResult == app::orchestration::SingleInstanceService::StartupResult::ExistingInstanceHandled)
        return EXIT_SUCCESS;
    if (startupResult == app::orchestration::SingleInstanceService::StartupResult::StartupFailed)
        return EXIT_FAILURE;

    w.show();
    return a.exec();
}
