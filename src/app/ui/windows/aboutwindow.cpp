#include "app/ui/windows/aboutwindow.h"
#include "app/ui/windowchrome.h"
#include "ui_aboutwindow.h"
#include "build_version.h"

namespace app::ui
{
extern app::core::Activate& activate;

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
    setWindowTitle(tr("Информация о программе"));
    ui->labelInfo->setText(
        tr("Программа настройки и градуировки SGITEm\n"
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





