#include "app/ui/windows/activatewindow.h"
#include "app/ui/windows/mainwindow.h"
#include "app/ui/windowchrome.h"
#include "ui_activatewindow.h"
#include "build_version.h"
#include <QMetaObject>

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
    if (auto* mw = qobject_cast<MainWindow*>(parent))
    {
        connect(this, &LicenseWindow::registered, mw, [mw]() {
            QMetaObject::invokeMethod(mw, "registered");
        });
    }

    QString text = QString("Ключ выдан: %1\r\n").arg(activate.GetOrgName());

    QString date = activate.GetExpireDate();
    if(!date.isEmpty())
        text.append("Дата истечения срока действия: " + activate.GetExpireDate() + "\r\n");

    text.append("\r\n");

    if(activate.IsExpired())
            text.append("Истек срок действия ключа!\r\n");

    if(activate.GetKeyInfo("sn"))
            text.append("Изменение серийного номера\r\n");

    if(activate.GetKeyInfo("Thresholds"))
            text.append("Изменение порогов\r\n");

    if(activate.GetKeyInfo("lifecounter"))
            text.append("Изменение срока жизни\r\n");

    if(activate.GetKeyInfo("sensortype"))
            text.append("Изменение типа сенсора\r\n");

    if(activate.GetKeyInfo("deviceclass"))
            text.append("Изменение типа датчика\r\n");

    if(activate.GetKeyInfo("sysinfo"))
            text.append("Системная информация\r\n");

    if(activate.GetKeyInfo("calibration"))
            text.append("Градуировка\r\n");

    if(activate.GetKeyInfo("tcomp"))
            text.append("Температурная компенсация\r\n");

    if(activate.GetKeyInfo("tThresholds"))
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






