#include "keygensettingsdialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QVBoxLayout>

namespace app::keygen
{
KeyGenSettingsDialog::KeyGenSettingsDialog(const KeyGenConfig& config, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Настройки генератора ключей"));
    resize(680, 520);

    auto* mainLayout = new QVBoxLayout(this);

    auto* apiGroup = new QGroupBox(QStringLiteral("Подключение к API"), this);
    auto* apiLayout = new QFormLayout(apiGroup);
    hostEdit = new QLineEdit(config.apiHost, apiGroup);
    portSpin = new QSpinBox(apiGroup);
    portSpin->setRange(1, 65535);
    portSpin->setValue(config.apiPort);
    httpsCheck = new QCheckBox(QStringLiteral("Использовать HTTPS"), apiGroup);
    httpsCheck->setChecked(config.apiUseHttps);
    tokenEdit = new QLineEdit(config.apiToken, apiGroup);
    tokenEdit->setEchoMode(QLineEdit::PasswordEchoOnEdit);
    apiLayout->addRow(QStringLiteral("Хост"), hostEdit);
    apiLayout->addRow(QStringLiteral("Порт"), portSpin);
    apiLayout->addRow(QString(), httpsCheck);
    apiLayout->addRow(QStringLiteral("Токен"), tokenEdit);

    auto* keysGroup = new QGroupBox(QStringLiteral("Ключевой материал"), this);
    auto* keysLayout = new QFormLayout(keysGroup);
    publicKeyEdit = new QPlainTextEdit(config.publicKey, keysGroup);
    publicKeyEdit->setPlaceholderText(QStringLiteral("Публичный ключ для проверки ключей"));
    publicKeyEdit->setMinimumHeight(100);
    privateKeyEdit = new QPlainTextEdit(config.privateKey, keysGroup);
    privateKeyEdit->setPlaceholderText(QStringLiteral("Приватный ключ для генерации ключей"));
    privateKeyEdit->setMinimumHeight(140);
    keysLayout->addRow(QStringLiteral("Публичный ключ"), publicKeyEdit);
    keysLayout->addRow(QStringLiteral("Приватный ключ"), privateKeyEdit);

    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    mainLayout->addWidget(apiGroup);
    mainLayout->addWidget(keysGroup);
    mainLayout->addWidget(buttonBox);
}

KeyGenConfig KeyGenSettingsDialog::config() const
{
    KeyGenConfig result;
    result.apiHost = hostEdit->text().trimmed();
    result.apiPort = portSpin->value();
    result.apiUseHttps = httpsCheck->isChecked();
    result.apiToken = tokenEdit->text().trimmed();
    result.publicKey = KeyGenConfig::NormalizeKeyMaterial(publicKeyEdit->toPlainText());
    result.privateKey = KeyGenConfig::NormalizeKeyMaterial(privateKeyEdit->toPlainText());
    return result;
}
} // namespace app::keygen
