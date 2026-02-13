#include "app/ui/activatewindow.h"
#include "app/ui/windowchrome.h"
#include "ui_activatewindow.h"
#include "build_version.h"

namespace app::ui
{
extern app::core::Activate& activate;

LicenseWindow::LicenseWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::LicenseWindow)
{
    ui->setupUi(this);


    windowchrome::applyNoMaximizeButtons(this, false);
    setFixedSize(size());
    setAttribute(Qt::WA_DeleteOnClose);
    ui->labelInfo->setText(ui->labelInfo->text()
                           .arg(VERSION_MAJOR)
                           .arg(VERSION_MINOR)
                           .arg(VERSION_MICRO)
                           .arg(VERSION_BUILD));

    connect(ui->okayButton, &QPushButton::clicked, this, &LicenseWindow::close);
    connect(ui->deleteKeyButton, &QPushButton::clicked, this, &LicenseWindow::deleteKeyButton);
    connect(this, SIGNAL(registered()), parent, SLOT(registered()));

    QString text = QString("Ключ выдан %1\r\n").arg(activate.GetOrgName());

    QString date = activate.GetExpireDate();
    if(!date.isEmpty())
        text.append("Дата истечения срока действия " + activate.GetExpireDate() + "\r\n");

    text.append("\r\n");

    if(activate.IsExpired())
            text.append("Истек срок действия ключа!\r\n");

    if(activate.GetKeyInfo("sn"))
            text.append("Изменение серийного номера\r\n");

    if(activate.GetKeyInfo("thresolds"))
            text.append("Изменение порогов\r\n");

    if(activate.GetKeyInfo("lifecounter"))
            text.append("Изменение срока жизни\r\n");

    if(activate.GetKeyInfo("sensortype"))
            text.append("Изменение типа сенсора\r\n");

    if(activate.GetKeyInfo("deviceclass"))
            text.append("Изменение типа датчика\r\n");

    if(activate.GetKeyInfo("sysinfo"))
            text.append("Системные настройки\r\n");

    if(activate.GetKeyInfo("calibration"))
            text.append("Градуировка\r\n");

    if(activate.GetKeyInfo("tcomp"))
            text.append("Температурная компенсация\r\n");

    if(activate.GetKeyInfo("tthresolds"))
            text.append("Изменение температурных порогов\r\n");

    ui->plainTextEdit->setPlainText(text);
    ui->plainTextEdit->setReadOnly(true);
}

void LicenseWindow::deleteKeyButton()
{
    activate.DeleteKey();
    close();
    emit registered();
}

LicenseWindow::~LicenseWindow()
{
    delete ui;
}
} // namespace app::ui




