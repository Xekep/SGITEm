#include "keygensettingsdialog.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QVBoxLayout>

#include "keygenbuildprofile.h"
#include "requester.h"

namespace app::keygen
{
KeyGenSettingsDialog::KeyGenSettingsDialog(const KeyGenConfig& config, QWidget* parent)
    : QDialog(parent)
    , initialConfig_(config)
{
    setWindowTitle(QStringLiteral("Параметры генератора ключей"));
    resize(buildprofile::kUsesEmbeddedKeys ? 520 : 620, buildprofile::kUsesEmbeddedKeys ? 220 : 320);

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(14, 14, 14, 14);
    mainLayout->setSpacing(10);

    if constexpr (buildprofile::kUsesEmbeddedKeys)
    {
        auto* infoGroup = new QGroupBox(QStringLiteral("Тестовая сборка"), this);
        auto* infoLayout = new QVBoxLayout(infoGroup);
        auto* description = new QLabel(
            QStringLiteral(
                "Эта сборка выпускает и проверяет ключи локально. "
                "RSA-пара вшивается при сборке из файлов src/keygen/keys."),
            infoGroup);
        description->setWordWrap(true);
        infoLayout->addWidget(description);

        auto* reminder = new QLabel(
            QStringLiteral(
                "Сетевые параметры и API-токен здесь не нужны: продовая серверная логика доступна только в основной сборке генератора."),
            infoGroup);
        reminder->setWordWrap(true);
        reminder->setStyleSheet(QStringLiteral("color: #475467;"));
        infoLayout->addWidget(reminder);
        mainLayout->addWidget(infoGroup);

        statusLabel_ = new QLabel(this);
        statusLabel_->setWordWrap(true);
        setStatus(QStringLiteral("Настраиваемых параметров у тестовой сборки нет."), true);
        mainLayout->addWidget(statusLabel_);
    }
    else
    {
        auto* infoGroup = new QGroupBox(QStringLiteral("Продовая сборка"), this);
        auto* infoLayout = new QVBoxLayout(infoGroup);
        auto* description = new QLabel(
            QStringLiteral(
                "Эта сборка не хранит RSA-ключи локально. Выпуск и проверка ключей выполняются только через серверный API."),
            infoGroup);
        description->setWordWrap(true);
        infoLayout->addWidget(description);
        mainLayout->addWidget(infoGroup);

        auto* apiGroup = new QGroupBox(QStringLiteral("Подключение к API"), this);
        auto* apiGroupLayout = new QVBoxLayout(apiGroup);
        apiGroupLayout->setSpacing(6);

        auto* apiForm = new QFormLayout();
        apiForm->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        apiForm->setHorizontalSpacing(10);
        apiForm->setVerticalSpacing(6);

        hostEdit_ = new QLineEdit(config.apiHost, apiGroup);
        hostEdit_->setPlaceholderText(QStringLiteral("localhost"));
        hostEdit_->setClearButtonEnabled(true);

        portSpin_ = new QSpinBox(apiGroup);
        portSpin_->setRange(1, 65535);
        portSpin_->setValue(config.apiPort);

        httpsCheck_ = new QCheckBox(QStringLiteral("Использовать HTTPS"), apiGroup);
        httpsCheck_->setChecked(config.apiUseHttps);

        tokenEdit_ = new QLineEdit(config.apiToken, apiGroup);
        tokenEdit_->setEchoMode(QLineEdit::PasswordEchoOnEdit);
        tokenEdit_->setPlaceholderText(QStringLiteral("Токен с правами read / issue / delete / admin"));
        tokenEdit_->setClearButtonEnabled(true);

        apiForm->addRow(QStringLiteral("Хост"), hostEdit_);
        apiForm->addRow(QStringLiteral("Порт"), portSpin_);
        apiForm->addRow(QString(), httpsCheck_);
        apiForm->addRow(QStringLiteral("Токен"), tokenEdit_);
        apiGroupLayout->addLayout(apiForm);

        testConnectionButton_ = new QPushButton(QStringLiteral("Проверить API"), apiGroup);
        apiGroupLayout->addWidget(testConnectionButton_, 0, Qt::AlignLeft);
        mainLayout->addWidget(apiGroup);

        auto* toolsLayout = new QHBoxLayout();
        guideButton_ = new QPushButton(QStringLiteral("Памятка"), this);
        importButton_ = new QPushButton(QStringLiteral("Импорт"), this);
        exportButton_ = new QPushButton(QStringLiteral("Экспорт"), this);
        toolsLayout->addWidget(guideButton_);
        toolsLayout->addStretch(1);
        toolsLayout->addWidget(importButton_);
        toolsLayout->addWidget(exportButton_);
        mainLayout->addLayout(toolsLayout);

        statusLabel_ = new QLabel(this);
        statusLabel_->setWordWrap(true);
        setStatus(QStringLiteral("Импорт и экспорт не сохраняют API-токен."), true);
        mainLayout->addWidget(statusLabel_);

        connect(testConnectionButton_, &QPushButton::clicked, this, [this]() {
            const KeyGenConfig cfg = this->config();
            const QString validationError = cfg.apiValidationError();
            if (!validationError.isEmpty())
            {
                setStatus(validationError, false);
                return;
            }

            testConnectionButton_->setEnabled(false);
            setStatus(QStringLiteral("Проверка подключения к API..."), true);

            auto* requester = new Requester(this);
            requester->setConnectionSettings(cfg.requesterSettings());
            requester->sendRequest(
                QStringLiteral("ping"),
                [this, requester](const QJsonObject& obj) {
                    requester->deleteLater();
                    const auto result = obj.value("result").toObject();
                    const auto actor = result.value("actor").toObject();
                    setStatus(
                        QStringLiteral("Подключение успешно: %1 (%2)")
                            .arg(actor.value("label").toString(), actor.value("scopesText").toString()),
                        true);
                    testConnectionButton_->setEnabled(true);
                },
                [this, requester](const QJsonObject& obj) {
                    requester->deleteLater();
                    setStatus(obj.value("reason").toString(QStringLiteral("Не удалось подключиться к API")), false);
                    testConnectionButton_->setEnabled(true);
                },
                Requester::Type::Get);
        });

        connect(importButton_, &QPushButton::clicked, this, [this]() {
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

            hostEdit_->setText(imported.apiHost);
            portSpin_->setValue(imported.apiPort);
            httpsCheck_->setChecked(imported.apiUseHttps);
            tokenEdit_->setText(imported.apiToken);
            setStatus(QStringLiteral("Настройки импортированы"), true);
        });

        connect(exportButton_, &QPushButton::clicked, this, [this]() {
            const QString filePath = QFileDialog::getSaveFileName(
                this,
                QStringLiteral("Экспорт настроек генератора"),
                QStringLiteral("keygen-settings.json"),
                QStringLiteral("JSON (*.json)"));
            if (filePath.isEmpty())
                return;

            QString error;
            if (!this->config().SaveToFile(filePath, &error))
            {
                setStatus(error, false);
                return;
            }
            setStatus(QStringLiteral("Настройки экспортированы"), true);
        });

        connect(guideButton_, &QPushButton::clicked, this, [this]() {
            QMessageBox::information(
                this,
                QStringLiteral("Развёртывание API"),
                QStringLiteral(
                    "1. Настрой web/config.local.php и базу данных.\n"
                    "2. Создай базу и выполни schema из web/sgitemkeys.sql.\n"
                    "3. Разверни web/ за nginx или Apache только по HTTPS.\n"
                    "4. Создай первый admin-токен через web/create_admin_token.php.\n"
                    "5. Сервер использует ключи из src/keygen/keys или явные key_public/key_private в config.local.php."));
        });
    }

    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttonBox);
}

void KeyGenSettingsDialog::setStatus(const QString& text, bool success)
{
    if (statusLabel_ == nullptr)
        return;

    statusLabel_->setText(text);
    statusLabel_->setStyleSheet(
        QStringLiteral("padding: 6px 10px; border-radius: 6px; background: %1; color: %2;")
            .arg(success ? QStringLiteral("#f5f8ff") : QStringLiteral("#fef3f2"))
            .arg(success ? QStringLiteral("#166534") : QStringLiteral("#b42318")));
}

KeyGenConfig KeyGenSettingsDialog::config() const
{
    if constexpr (buildprofile::kUsesEmbeddedKeys)
    {
        return initialConfig_;
    }

    KeyGenConfig result;
    result.apiHost = hostEdit_ == nullptr ? QString() : hostEdit_->text().trimmed();
    result.apiPort = portSpin_ == nullptr ? 443 : portSpin_->value();
    result.apiUseHttps = httpsCheck_ != nullptr && httpsCheck_->isChecked();
    result.apiToken = tokenEdit_ == nullptr ? QString() : tokenEdit_->text().trimmed();
    return result;
}
} // namespace app::keygen
