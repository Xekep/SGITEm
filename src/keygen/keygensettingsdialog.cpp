#include "keygensettingsdialog.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QVBoxLayout>

#include "requester.h"

namespace app::keygen
{
KeyGenSettingsDialog::KeyGenSettingsDialog(const KeyGenConfig& config, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Настройки генератора ключей"));
    resize(720, 560);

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

    auto* apiButtons = new QHBoxLayout();
    testConnectionButton = new QPushButton(QStringLiteral("Проверить подключение"), apiGroup);
    importButton = new QPushButton(QStringLiteral("Импорт"), apiGroup);
    exportButton = new QPushButton(QStringLiteral("Экспорт"), apiGroup);
    apiButtons->addWidget(testConnectionButton);
    apiButtons->addStretch(1);
    apiButtons->addWidget(importButton);
    apiButtons->addWidget(exportButton);
    apiLayout->addRow(QString(), apiButtons);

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

    guideButton = new QPushButton(QStringLiteral("Инструкция по развёртыванию"), this);
    statusLabel = new QLabel(this);
    statusLabel->setWordWrap(true);
    statusLabel->setText(QStringLiteral(
        "Конфигурация API хранится в web/config.local.php. "
        "Первый admin-токен создаётся через web/create_admin_token.php."));

    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    mainLayout->addWidget(apiGroup);
    mainLayout->addWidget(keysGroup);
    mainLayout->addWidget(guideButton, 0, Qt::AlignLeft);
    mainLayout->addWidget(statusLabel);
    mainLayout->addWidget(buttonBox);

    connect(testConnectionButton, &QPushButton::clicked, this, [this]() {
        const KeyGenConfig cfg = currentConfig();
        const QString validationError = cfg.apiValidationError();
        if (!validationError.isEmpty())
        {
            setStatus(validationError, false);
            return;
        }

        testConnectionButton->setEnabled(false);
        setStatus(QStringLiteral("Проверка подключения..."), true);

        auto* requester = new Requester(this);
        requester->setConnectionSettings(cfg.requesterSettings());
        requester->sendRequest(
            QStringLiteral("ping"),
            [this, requester](const QJsonObject& obj) {
                Q_UNUSED(requester)
                const auto result = obj.value("result").toObject();
                const auto actor = result.value("actor").toObject();
                setStatus(
                    QStringLiteral("Подключение успешно: %1 (%2)")
                        .arg(actor.value("label").toString(), actor.value("scopesText").toString()),
                    true);
                testConnectionButton->setEnabled(true);
            },
            [this, requester](const QJsonObject& obj) {
                Q_UNUSED(requester)
                setStatus(obj.value("reason").toString(QStringLiteral("Не удалось подключиться к API")), false);
                testConnectionButton->setEnabled(true);
            },
            Requester::Type::Get);
    });

    connect(importButton, &QPushButton::clicked, this, [this]() {
        const QString filePath = QFileDialog::getOpenFileName(
            this,
            QStringLiteral("Импорт настроек генератора"),
            QString(),
            QStringLiteral("JSON (*.json);;Все файлы (*.*)"));
        if (filePath.isEmpty())
            return;

        KeyGenConfig imported;
        QString error;
        if (!KeyGenConfig::LoadFromFile(filePath, &imported, &error))
        {
            setStatus(error, false);
            return;
        }

        hostEdit->setText(imported.apiHost);
        portSpin->setValue(imported.apiPort);
        httpsCheck->setChecked(imported.apiUseHttps);
        tokenEdit->setText(imported.apiToken);
        publicKeyEdit->setPlainText(imported.publicKey);
        privateKeyEdit->setPlainText(imported.privateKey);
        setStatus(QStringLiteral("Настройки импортированы"), true);
    });

    connect(exportButton, &QPushButton::clicked, this, [this]() {
        const QString filePath = QFileDialog::getSaveFileName(
            this,
            QStringLiteral("Экспорт настроек генератора"),
            QStringLiteral("keygen-settings.json"),
            QStringLiteral("JSON (*.json)"));
        if (filePath.isEmpty())
            return;

        QString error;
        if (!currentConfig().SaveToFile(filePath, &error))
        {
            setStatus(error, false);
            return;
        }
        setStatus(QStringLiteral("Настройки экспортированы"), true);
    });

    connect(guideButton, &QPushButton::clicked, this, [this]() {
        QMessageBox::information(
            this,
            QStringLiteral("Развёртывание"),
            QStringLiteral(
                "1. Скопируй web/config.local.example.php в web/config.local.php и заполни доступ к БД.\n"
                "2. Создай базу и выполни schema из web/sgitemkeys.sql.\n"
                "3. Разверни web/ за nginx или Apache только по HTTPS.\n"
                "4. Создай первый admin-токен через web/create_admin_token.php.\n"
                "5. Используй admin-токен для выдачи остальных токенов по ролям."));
    });
}

void KeyGenSettingsDialog::setStatus(const QString& text, bool success)
{
    statusLabel->setText(text);
    statusLabel->setStyleSheet(QStringLiteral("color: %1;")
                                   .arg(success ? QStringLiteral("#166534") : QStringLiteral("#b42318")));
}

KeyGenConfig KeyGenSettingsDialog::currentConfig() const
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

KeyGenConfig KeyGenSettingsDialog::config() const
{
    return currentConfig();
}
} // namespace app::keygen
