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
namespace
{
void appendActivationLine(QString& text, const QString& line)
{
    text.append(line);
    text.append(QStringLiteral("\r\n"));
}

QString buildActivationSummary(app::core::Activate& activate)
{
    QString text = app::core::utf8::u8s(u8"Ключ выдан: %1\r\n").arg(activate.GetOrgName());

    const QString date = activate.GetExpireDate();
    if (!date.isEmpty())
        appendActivationLine(text, app::core::utf8::u8s(u8"Дата истечения срока действия: %1").arg(date));

    text.append(QStringLiteral("\r\n"));

    if (activate.IsExpired())
        appendActivationLine(text, app::core::utf8::u8s(u8"Истек срок действия ключа!"));

    if (activate.HasAccess(app::core::access_keys::kSerialNumber))
        appendActivationLine(text, app::core::utf8::u8s(u8"Изменение серийного номера"));

    if (activate.HasAccess(app::core::access_keys::kThresholds))
        appendActivationLine(text, app::core::utf8::u8s(u8"Изменение порогов"));

    if (activate.HasAccess(app::core::access_keys::kSensorResource))
        appendActivationLine(text, app::core::utf8::u8s(u8"Изменение ресурса сенсора"));

    if (activate.HasAccess(app::core::access_keys::kSensorType))
        appendActivationLine(text, app::core::utf8::u8s(u8"Изменение типа сенсора"));

    if (activate.HasAccess(app::core::access_keys::kDeviceClass))
        appendActivationLine(text, app::core::utf8::u8s(u8"Изменение типа датчика"));

    if (activate.HasAccess(app::core::access_keys::kSystemInfo))
        appendActivationLine(text, app::core::utf8::u8s(u8"Системная информация"));

    if (activate.HasAccess(app::core::access_keys::kCalibration))
        appendActivationLine(text, app::core::utf8::u8s(u8"Градуировка"));

    if (activate.HasAccess(app::core::access_keys::kTempComp))
        appendActivationLine(text, app::core::utf8::u8s(u8"Температурная компенсация"));

    if (activate.HasAccess(app::core::access_keys::kTempThresholds))
        appendActivationLine(text, app::core::utf8::u8s(u8"Изменение температурных порогов"));

    return text;
}
} // namespace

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

    ui->plainTextEdit->setPlainText(buildActivationSummary(activate_));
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








