#include "app/ui/windows/settingswindow.h"
#include "app/ui/windowchrome.h"
#include "ui_settingswindow.h"

namespace app::ui
{
extern app::core::Activate& activate;

SettingsWindow::SettingsWindow(app::core::Settings* settings, QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::SettingsWindow),
    settings(settings)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_DeleteOnClose);

    windowchrome::applyNoMaximizeButtons(this, false);
    setFixedSize(size());

    QPushButton *_okaylButton = ui->buttonBox->button(QDialogButtonBox::Ok);
    QPushButton *_cancelButton = ui->buttonBox->button(QDialogButtonBox::Cancel);

    connect(_cancelButton, &QPushButton::clicked, this, &SettingsWindow::cancelButton);
    connect(_okaylButton, &QPushButton::clicked, this, &SettingsWindow::okayButton);

    QList<QSerialPortInfo> availablePorts = QSerialPortInfo::availablePorts();

    QList<QString> ports;
    foreach(QSerialPortInfo port, availablePorts)
        ports.append(port.portName());

    std::sort(ports.begin(), ports.end());

    ui->PortsComboBox->addItems(ports);

    if (this->settings != nullptr)
    {
        ui->PortsComboBox->setCurrentText(this->settings->PortName);
        ui->legacyProtocolCheckBox->setChecked(this->settings->LegacyProtocolEnabled);
        ui->signalStatsCheckBox->setChecked(this->settings->SignalStatsEnabled);
    }
}

SettingsWindow::~SettingsWindow()
{
    delete ui;
}
//------------------------------------------------------------------------------
void SettingsWindow::okayButton()
{
    if (settings == nullptr)
    {
        close();
        return;
    }

    QString portName = ui->PortsComboBox->currentText();

    settings->PortName = portName;
    settings->LegacyProtocolEnabled = ui->legacyProtocolCheckBox->isChecked();
    settings->SignalStatsEnabled = ui->signalStatsCheckBox->isChecked();
    settings->saveSettings();

    close();
}
//------------------------------------------------------------------------------
void SettingsWindow::cancelButton()
{
    close();
}
} // namespace app::ui






