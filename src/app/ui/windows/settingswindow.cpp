#include "app/ui/windows/settingswindow.h"
#include "app/ui/windowchrome.h"
#include "ui_settingswindow.h"

namespace app::ui
{
SettingsWindow::SettingsWindow(app::core::Settings* settings, QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::SettingsWindow),
    settings(settings)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_DeleteOnClose);

    windowchrome::applyNoMaximizeButtons(this, false);
    setFixedSize(size());

    QPushButton* okayButton = ui->buttonBox->button(QDialogButtonBox::Ok);
    QPushButton* cancelButton = ui->buttonBox->button(QDialogButtonBox::Cancel);

    connect(cancelButton, &QPushButton::clicked, this, &SettingsWindow::cancelButton);
    connect(okayButton, &QPushButton::clicked, this, &SettingsWindow::okayButton);

    QList<QSerialPortInfo> availablePorts = QSerialPortInfo::availablePorts();

    QList<QString> ports;
    for (const QSerialPortInfo& port : availablePorts)
        ports.append(port.portName());

    std::sort(ports.begin(), ports.end());

    ui->PortsComboBox->addItems(ports);

    if (this->settings != nullptr)
    {
        ui->PortsComboBox->setCurrentText(this->settings->App().portName);
        ui->legacyProtocolCheckBox->setChecked(this->settings->App().legacyProtocolEnabled);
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

    settings->App().portName = portName;
    settings->App().legacyProtocolEnabled = ui->legacyProtocolCheckBox->isChecked();
    settings->saveSettings();

    close();
}
//------------------------------------------------------------------------------
void SettingsWindow::cancelButton()
{
    close();
}
} // namespace app::ui
