#include "app/ui/windows/activatewindow.h"
#include "app/ui/windows/mainwindow.h"
#include "app/ui/windowchrome.h"
#include "app/core/accesskeys.h"
#include "ui_activatewindow.h"
#include "build_version.h"
#include <QMetaObject>
#include "app/core/utf8text.h"

namespace app::ui
{
ActivationWindow::ActivationWindow(app::core::Activate& activate, QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::LicenseWindow),
    activate_(activate)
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

    connect(ui->okayButton, &QPushButton::clicked, this, &ActivationWindow::close);
    connect(ui->deleteKeyButton, &QPushButton::clicked, this, &ActivationWindow::deleteActivationKey);
    if (auto* mw = qobject_cast<MainWindow*>(parent))
    {
        connect(this, &ActivationWindow::activationStateChanged, mw, [mw]() {
            QMetaObject::invokeMethod(mw, "applyRegisteredUiState");
        });
    }

    QString text = app::core::utf8::u8s(u8"Ключ выдан: %1\r\n").arg(activate_.GetOrgName());

    QString date = activate_.GetExpireDate();
    if(!date.isEmpty())
        text.append(app::core::utf8::u8s(u8"Дата истечения срока действия: ") + activate_.GetExpireDate() + "\r\n");

    text.append("\r\n");

    if(activate_.IsExpired())
            text.append(app::core::utf8::u8s(u8"Истек срок действия ключа!\r\n"));

    if(activate_.HasAccess(app::core::access_keys::kSerialNumber))
            text.append(app::core::utf8::u8s(u8"Изменение серийного номера\r\n"));

    if(activate_.HasAccess(app::core::access_keys::kThresholds))
            text.append(app::core::utf8::u8s(u8"Изменение порогов\r\n"));

    if(activate_.HasAccess(app::core::access_keys::kLifeCounter))
            text.append(app::core::utf8::u8s(u8"Изменение срока жизни\r\n"));

    if(activate_.HasAccess(app::core::access_keys::kSensorType))
            text.append(app::core::utf8::u8s(u8"Изменение типа сенсора\r\n"));

    if(activate_.HasAccess(app::core::access_keys::kDeviceClass))
            text.append(app::core::utf8::u8s(u8"Изменение типа датчика\r\n"));

    if(activate_.HasAccess(app::core::access_keys::kSystemInfo))
            text.append(app::core::utf8::u8s(u8"Системная информация\r\n"));

    if(activate_.HasAccess(app::core::access_keys::kCalibration))
            text.append(app::core::utf8::u8s(u8"Градуировка\r\n"));

    if(activate_.HasAccess(app::core::access_keys::kTempComp))
            text.append(app::core::utf8::u8s(u8"Температурная компенсация\r\n"));

    if(activate_.HasAccess(app::core::access_keys::kTempThresholds))
            text.append(app::core::utf8::u8s(u8"Изменение температурных порогов\r\n"));

    ui->plainTextEdit->setPlainText(text);
    ui->plainTextEdit->setReadOnly(true);
}

void ActivationWindow::deleteActivationKey()
{
    activate_.DeleteKey();
    close();
    emit activationStateChanged();
}

ActivationWindow::~ActivationWindow()
{
    delete ui;
}
} // namespace app::ui









