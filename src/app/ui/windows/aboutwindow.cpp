#include "app/ui/windows/aboutwindow.h"
#include "app/ui/windowchrome.h"
#include "ui_aboutwindow.h"
#include "build_version.h"
#include "app/core/utf8text.h"

namespace app::ui
{
AboutWindow::AboutWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::AboutWindow)
{
    ui->setupUi(this);


    const QSize fixedAboutSize(299, 190);
    resize(fixedAboutSize);
    windowchrome::applyNoMaximizeButtons(this, false);
    setFixedSize(fixedAboutSize);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(app::core::utf8::u8s(u8"Информация о программе"));
    ui->labelInfo->setText(
        QString::fromUtf8("Программа настройки и градуировки SGITEm\n"
                          "Версия: %1.%2.%3 сборка %4\n"
                          "© ООО «СПб Институт Теплоэнергетики».\n"
                          "Все права защищены.")
            .arg(VERSION_MAJOR)
            .arg(VERSION_MINOR)
            .arg(VERSION_MICRO)
            .arg(VERSION_BUILD));
}

AboutWindow::~AboutWindow()
{
    delete ui;
}
} // namespace app::ui




