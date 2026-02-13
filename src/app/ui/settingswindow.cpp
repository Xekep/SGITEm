#include "app/ui/settingswindow.h"
#include "app/ui/windowchrome.h"
#include "ui_settingswindow.h"

namespace app::ui
{
extern app::core::Settings* mySettings;
extern app::core::Activate& activate;

SettingsWindow::SettingsWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::SettingsWindow)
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

    ui->PortsComboBox->setCurrentText(mySettings->PortName);
    ui->legacyProtocolCheckBox->setChecked(mySettings->LegacyProtocolEnabled);
}

SettingsWindow::~SettingsWindow()
{
    delete ui;
}
//------------------------------------------------------------------------------
void SettingsWindow::okayButton()
{
    QString portName = ui->PortsComboBox->currentText();

    mySettings->PortName = portName;
    mySettings->LegacyProtocolEnabled = ui->legacyProtocolCheckBox->isChecked();
    mySettings->saveSettings();

    close();
}
//------------------------------------------------------------------------------
void SettingsWindow::cancelButton()
{
    close();
}
} // namespace app::ui





