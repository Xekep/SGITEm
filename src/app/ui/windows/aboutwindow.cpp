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
    setWindowTitle(QString::fromUtf8(u8"РРЅС„РѕСЂРјР°С†РёСЏ Рѕ РїСЂРѕРіСЂР°РјРјРµ"));
    ui->labelInfo->setText(
        QString::fromUtf8(u8"РџСЂРѕРіСЂР°РјРјР° РЅР°СЃС‚СЂРѕР№РєРё Рё РіСЂР°РґСѓРёСЂРѕРІРєРё SGITEm\n"
                           u8"Р’РµСЂСЃРёСЏ: %1.%2.%3 СЃР±РѕСЂРєР° %4\n"
                           u8"В© РћРћРћ В«РЎРџР± РРЅСЃС‚РёС‚СѓС‚ РўРµРїР»РѕСЌРЅРµСЂРіРµС‚РёРєРёВ».\n"
                           u8"Р’СЃРµ РїСЂР°РІР° Р·Р°С‰РёС‰РµРЅС‹.")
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





