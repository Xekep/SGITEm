#include "mainwindow.h"
#include "keygenbuildprofile.h"

#include <QApplication>
#include <QFont>
#include <QFontDatabase>

namespace
{
void applyBundledUiFont(QApplication& app)
{
    const int uiFontId = QFontDatabase::addApplicationFont(":/fonts/segoeui.ttf");
    if (uiFontId < 0)
        return;

    const QStringList families = QFontDatabase::applicationFontFamilies(uiFontId);
    if (families.isEmpty())
        return;

    const QString uiFamily = families.constFirst();
    QFont::insertSubstitution(QStringLiteral("MS Shell Dlg"), uiFamily);
    QFont::insertSubstitution(QStringLiteral("MS Shell Dlg 2"), uiFamily);
    QFont::insertSubstitution(QStringLiteral("Segoe UI"), uiFamily);

    QFont font = app.font();
    font.setFamily(uiFamily);
    app.setFont(font);
}
} // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("SGITEm"));
    QApplication::setApplicationName(QString::fromLatin1(app::keygen::buildprofile::kQtApplicationName));
    QApplication::setStyle(QStringLiteral("fusion"));
    applyBundledUiFont(app);

    app::keygen::MainWindow window;
    window.show();
    return app.exec();
}
