#include "keygensettingsdialog.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QMessageBox>
#include <QVBoxLayout>

#include "app/core/utf8text.h"
#include "keygenbuildprofile.h"
#include "requester.h"

namespace app::keygen
{
KeyGenSettingsDialog::KeyGenSettingsDialog(const KeyGenConfig& config, QWidget* parent)
    : QDialog(parent)
    , initialConfig_(config)
{
    setWindowTitle(app::core::utf8::u8s(u8"Параметры генератора ключей"));
    resize(buildprofile::kUsesEmbeddedKeys ? 520 : 620, buildprofile::kUsesEmbeddedKeys ? 220 : 320);

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(14, 14, 14, 14);
    mainLayout->setSpacing(10);

    if constexpr (buildprofile::kUsesEmbeddedKeys)
    {
        auto* infoGroup = new QGroupBox(app::core::utf8::u8s(u8"Тестовая сборка"), this);
        auto* infoLayout = new QVBoxLayout(infoGroup);
        auto* description = new QLabel(
            app::core::utf8::u8s(
                u8"Эта сборка выпускает и проверяет ключи локально. "
                u8"RSA-пара вшивается при сборке из файлов src/keygen/keys."),
            infoGroup);
        description->setWordWrap(true);
        infoLayout->addWidget(description);

        auto* reminder = new QLabel(
            app::core::utf8::u8s(
                u8"Сетевые параметры и API-токен здесь не нужны: продовая серверная "
                u8"логика доступна только в основной сборке генератора."),
            infoGroup);
        reminder->setWordWrap(true);
        reminder->setStyleSheet(QStringLiteral("color: #475467;"));
        infoLayout->addWidget(reminder);
        mainLayout->addWidget(infoGroup);

        statusLabel_ = new QLabel(this);
        statusLabel_->setWordWrap(true);
        setStatus(app::core::utf8::u8s(u8"Настраиваемых параметров у тестовой сборки нет."), true);
        mainLayout->addWidget(statusLabel_);
    }
    else
    {
        auto* infoGroup = new QGroupBox(app::core::utf8::u8s(u8"Продовая сборка"), this);
        auto* infoLayout = new QVBoxLayout(infoGroup);
        auto* description = new QLabel(
            app::core::utf8::u8s(
                u8"Эта сборка не хранит RSA-ключи локально. Выпуск и проверка ключей "
                u8"выполняются только через серверный API."),
            infoGroup);
        description->setWordWrap(true);
        infoLayout->addWidget(description);
        mainLayout->addWidget(infoGroup);

        auto* apiGroup = new QGroupBox(app::core::utf8::u8s(u8"Подключение к API"), this);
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

        httpsCheck_ = new QCheckBox(app::core::utf8::u8s(u8"Использовать HTTPS"), apiGroup);
        httpsCheck_->setChecked(config.apiUseHttps);

        tokenEdit_ = new QLineEdit(config.apiToken, apiGroup);
        tokenEdit_->setEchoMode(QLineEdit::PasswordEchoOnEdit);
        tokenEdit_->setPlaceholderText(app::core::utf8::u8s(u8"Токен с правами read / issue / delete / admin"));
        tokenEdit_->setClearButtonEnabled(true);

        apiForm->addRow(app::core::utf8::u8s(u8"Хост"), hostEdit_);
        apiForm->addRow(app::core::utf8::u8s(u8"Порт"), portSpin_);
        apiForm->addRow(QString(), httpsCheck_);
        apiForm->addRow(app::core::utf8::u8s(u8"Токен"), tokenEdit_);
        apiGroupLayout->addLayout(apiForm);

        testConnectionButton_ = new QPushButton(app::core::utf8::u8s(u8"Проверить API"), apiGroup);
        apiGroupLayout->addWidget(testConnectionButton_, 0, Qt::AlignLeft);
        mainLayout->addWidget(apiGroup);

        auto* toolsLayout = new QHBoxLayout();
        guideButton_ = new QPushButton(app::core::utf8::u8s(u8"Памятка"), this);
        importButton_ = new QPushButton(app::core::utf8::u8s(u8"Импорт"), this);
        exportButton_ = new QPushButton(app::core::utf8::u8s(u8"Экспорт"), this);
        toolsLayout->addWidget(guideButton_);
        toolsLayout->addStretch(1);
        toolsLayout->addWidget(importButton_);
        toolsLayout->addWidget(exportButton_);
        mainLayout->addLayout(toolsLayout);

        statusLabel_ = new QLabel(this);
        statusLabel_->setWordWrap(true);
        setStatus(app::core::utf8::u8s(u8"Импорт и экспорт не сохраняют API-токен."), true);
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
            setStatus(app::core::utf8::u8s(u8"Проверка подключения к API..."), true);

            auto* requester = new Requester(this);
            requester->setConnectionSettings(cfg.requesterSettings());
            requester->sendRequest(
                QStringLiteral("ping"),
                [this, requester](const QJsonObject& obj) {
                    requester->deleteLater();
                    const auto result = obj.value("result").toObject();
                    const auto actor = result.value("actor").toObject();
                    setStatus(
                        app::core::utf8::u8s(u8"Подключение успешно: %1 (%2)")
                            .arg(actor.value("label").toString(), actor.value("scopesText").toString()),
                        true);
                    testConnectionButton_->setEnabled(true);
                },
                [this, requester](const QJsonObject& obj) {
                    requester->deleteLater();
                    setStatus(
                        obj.value("reason").toString(app::core::utf8::u8s(u8"Не удалось подключиться к API")),
                        false);
                    testConnectionButton_->setEnabled(true);
                },
                Requester::Type::Get);
        });

        connect(importButton_, &QPushButton::clicked, this, [this]() {
            const QString filePath = QFileDialog::getOpenFileName(
                this,
                app::core::utf8::u8s(u8"Импорт настроек генератора"),
                QString(),
                app::core::utf8::u8s(u8"JSON (*.json);;Все файлы (*.*)"));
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
            setStatus(app::core::utf8::u8s(u8"Настройки импортированы"), true);
        });

        connect(exportButton_, &QPushButton::clicked, this, [this]() {
            const QString filePath = QFileDialog::getSaveFileName(
                this,
                app::core::utf8::u8s(u8"Экспорт настроек генератора"),
                QStringLiteral("keygen-settings.json"),
                app::core::utf8::u8s(u8"JSON (*.json)"));
            if (filePath.isEmpty())
                return;

            QString error;
            if (!this->config().SaveToFile(filePath, &error))
            {
                setStatus(error, false);
                return;
            }
            setStatus(app::core::utf8::u8s(u8"Настройки экспортированы"), true);
        });

        connect(guideButton_, &QPushButton::clicked, this, [this]() {
            QMessageBox::information(
                this,
                app::core::utf8::u8s(u8"Развёртывание API"),
                app::core::utf8::u8s(
                    u8"1. Настрой web/config.local.php и базу данных.\n"
                    u8"2. Создай базу и выполни schema из web/sgitemkeys.sql.\n"
                    u8"3. Разверни web/ за nginx или Apache только по HTTPS.\n"
                    u8"4. Создай первый admin-токен через web/create_admin_token.php.\n"
                    u8"5. Сервер использует ключи из src/keygen/keys или явные "
                    u8"key_public/key_private в config.local.php."));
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
