#include "keygensettingsdialog.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QVBoxLayout>

#include "requester.h"

namespace app::keygen
{
namespace
{
void applyKeyEditStyle(QPlainTextEdit* edit, int minimumHeight, const QString& placeholder)
{
    if (edit == nullptr)
        return;

    edit->setMinimumHeight(minimumHeight);
    edit->setPlaceholderText(placeholder);
    edit->setTabChangesFocus(true);
    edit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
}
} // namespace

KeyGenSettingsDialog::KeyGenSettingsDialog(const KeyGenConfig& config, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Параметры генератора ключей"));
    resize(760, 620);

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(16, 16, 16, 16);
    mainLayout->setSpacing(12);

    auto* introLabel = new QLabel(
        QStringLiteral(
            "Выбери режим работы генератора. В API-режиме используются серверный справочник организаций "
            "и журнал ключей. В локальном режиме ключи генерируются вручную по введённым данным."),
        this);
    introLabel->setWordWrap(true);
    introLabel->setStyleSheet(QStringLiteral("color: #475467;"));
    mainLayout->addWidget(introLabel);

    auto* modeGroup = new QGroupBox(QStringLiteral("Режим работы"), this);
    auto* modeLayout = new QVBoxLayout(modeGroup);
    modeLayout->setSpacing(8);

    apiModeRadioButton_ = new QRadioButton(QStringLiteral("Работа через API"), modeGroup);
    localModeRadioButton_ = new QRadioButton(QStringLiteral("Локальная генерация"), modeGroup);

    auto* modeButtonsLayout = new QHBoxLayout();
    modeButtonsLayout->addWidget(apiModeRadioButton_);
    modeButtonsLayout->addWidget(localModeRadioButton_);
    modeButtonsLayout->addStretch(1);
    modeLayout->addLayout(modeButtonsLayout);

    modeDescriptionLabel_ = new QLabel(modeGroup);
    modeDescriptionLabel_->setWordWrap(true);
    modeLayout->addWidget(modeDescriptionLabel_);

    mainLayout->addWidget(modeGroup);

    modeStack_ = new QStackedWidget(this);

    auto* apiPage = new QWidget(modeStack_);
    auto* apiPageLayout = new QVBoxLayout(apiPage);
    apiPageLayout->setContentsMargins(0, 0, 0, 0);
    apiPageLayout->setSpacing(10);

    auto* apiGroup = new QGroupBox(QStringLiteral("Подключение к API"), apiPage);
    auto* apiGroupLayout = new QVBoxLayout(apiGroup);
    apiGroupLayout->setSpacing(8);

    auto* apiHelpLabel = new QLabel(
        QStringLiteral(
            "Используется для справочника организаций, журнала ключей и управления токенами. "
            "Здесь достаточно настроить сервер и рабочий токен."),
        apiGroup);
    apiHelpLabel->setWordWrap(true);
    apiHelpLabel->setStyleSheet(QStringLiteral("color: #475467;"));
    apiGroupLayout->addWidget(apiHelpLabel);

    auto* apiForm = new QFormLayout();
    apiForm->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    apiForm->setHorizontalSpacing(12);
    apiForm->setVerticalSpacing(8);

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

    auto* exportHintLabel = new QLabel(
        QStringLiteral("Обычный экспорт сохраняет безопасную конфигурацию без API-токена и приватного ключа."),
        apiGroup);
    exportHintLabel->setWordWrap(true);
    exportHintLabel->setStyleSheet(QStringLiteral("color: #667085;"));
    apiGroupLayout->addWidget(exportHintLabel);

    apiPageLayout->addWidget(apiGroup);
    apiPageLayout->addStretch(1);

    auto* localPage = new QWidget(modeStack_);
    auto* localPageLayout = new QVBoxLayout(localPage);
    localPageLayout->setContentsMargins(0, 0, 0, 0);
    localPageLayout->setSpacing(10);

    auto* localGroup = new QGroupBox(QStringLiteral("Локальная генерация"), localPage);
    auto* localGroupLayout = new QVBoxLayout(localGroup);
    localGroupLayout->setSpacing(8);

    auto* localHelpLabel = new QLabel(
        QStringLiteral(
            "Используется, когда нужно генерировать ключи без серверного справочника организаций. "
            "В этом режиме организация и её ID вводятся вручную в основном окне."),
        localGroup);
    localHelpLabel->setWordWrap(true);
    localHelpLabel->setStyleSheet(QStringLiteral("color: #475467;"));
    localGroupLayout->addWidget(localHelpLabel);

    privateKeyEdit_ = new QPlainTextEdit(config.privateKey, localGroup);
    applyKeyEditStyle(privateKeyEdit_, 180, QStringLiteral("Приватный ключ для локальной генерации ключей"));

    auto* localForm = new QFormLayout();
    localForm->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);
    localForm->setHorizontalSpacing(12);
    localForm->setVerticalSpacing(8);
    localForm->addRow(QStringLiteral("Приватный ключ"), privateKeyEdit_);
    localGroupLayout->addLayout(localForm);

    localModeWarningLabel_ = new QLabel(localGroup);
    localModeWarningLabel_->setWordWrap(true);
    localGroupLayout->addWidget(localModeWarningLabel_);

    auto* securityHintLabel = new QLabel(
        QStringLiteral(
            "Приватный ключ не сохраняется в локальные настройки программы. "
            "После перезапуска его нужно ввести заново или загрузить из конфигурационного файла."),
        localGroup);
    securityHintLabel->setWordWrap(true);
    securityHintLabel->setStyleSheet(QStringLiteral("color: #b54708;"));
    localGroupLayout->addWidget(securityHintLabel);

    localPageLayout->addWidget(localGroup);
    localPageLayout->addStretch(1);

    modeStack_->addWidget(apiPage);
    modeStack_->addWidget(localPage);
    mainLayout->addWidget(modeStack_);

    verifyGroup_ = new QGroupBox(QStringLiteral("Локальная проверка ключей"), this);
    auto* verifyLayout = new QVBoxLayout(verifyGroup_);
    verifyLayout->setSpacing(8);

    auto* verifyHelpLabel = new QLabel(
        QStringLiteral(
            "Этот блок нужен только для локальной проверки уже выпущенных ключей. "
            "В API-режиме кнопка проверки работает через сервер и публичный ключ на рабочем месте не требуется."),
        verifyGroup_);
    verifyHelpLabel->setWordWrap(true);
    verifyHelpLabel->setStyleSheet(QStringLiteral("color: #475467;"));
    verifyLayout->addWidget(verifyHelpLabel);

    publicKeyEdit_ = new QPlainTextEdit(config.publicKey, verifyGroup_);
    applyKeyEditStyle(publicKeyEdit_, 96, QStringLiteral("Публичный ключ для локальной проверки ключей"));

    auto* verifyForm = new QFormLayout();
    verifyForm->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);
    verifyForm->setHorizontalSpacing(12);
    verifyForm->setVerticalSpacing(8);
    verifyForm->addRow(QStringLiteral("Публичный ключ"), publicKeyEdit_);
    verifyLayout->addLayout(verifyForm);

    mainLayout->addWidget(verifyGroup_);

    auto* toolsLayout = new QHBoxLayout();
    guideButton_ = new QPushButton(QStringLiteral("Памятка по развёртыванию API"), this);
    importButton_ = new QPushButton(QStringLiteral("Импорт"), this);
    exportButton_ = new QPushButton(QStringLiteral("Экспорт"), this);
    toolsLayout->addWidget(guideButton_);
    toolsLayout->addStretch(1);
    toolsLayout->addWidget(importButton_);
    toolsLayout->addWidget(exportButton_);
    mainLayout->addLayout(toolsLayout);

    statusLabel_ = new QLabel(this);
    statusLabel_->setWordWrap(true);
    statusLabel_->setMinimumHeight(44);
    setStatus(
        QStringLiteral(
            "Конфигурация API хранится в web/config.local.php. "
            "Первый admin-токен создаётся через web/create_admin_token.php."),
        true);
    mainLayout->addWidget(statusLabel_);

    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttonBox);

    apiModeRadioButton_->setChecked(!config.usesLocalGenerationMode());
    localModeRadioButton_->setChecked(config.usesLocalGenerationMode());

    connect(apiModeRadioButton_, &QRadioButton::toggled, this, [this](bool checked) {
        if (checked)
            updateModeUi();
    });
    connect(localModeRadioButton_, &QRadioButton::toggled, this, [this](bool checked) {
        if (checked)
            updateModeUi();
    });
    connect(privateKeyEdit_, &QPlainTextEdit::textChanged, this, &KeyGenSettingsDialog::updateModeUi);
    updateModeUi();

    connect(testConnectionButton_, &QPushButton::clicked, this, [this]() {
        const KeyGenConfig cfg = currentConfig();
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
        publicKeyEdit_->setPlainText(imported.publicKey);
        privateKeyEdit_->setPlainText(imported.privateKey);
        apiModeRadioButton_->setChecked(!imported.usesLocalGenerationMode());
        localModeRadioButton_->setChecked(imported.usesLocalGenerationMode());
        updateModeUi();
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
        if (!currentConfig().SaveToFile(filePath, &error))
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
                "1. Скопируй web/config.local.example.php в web/config.local.php и заполни доступ к БД.\n"
                "2. Если в API-режиме нужна проверка ключей, задай key_public в config.local.php.\n"
                "3. Создай базу и выполни schema из web/sgitemkeys.sql.\n"
                "4. Разверни web/ за nginx или Apache только по HTTPS.\n"
                "5. Создай первый admin-токен через web/create_admin_token.php.\n"
                "6. Используй admin-токен для выпуска остальных токенов по ролям."));
    });
}

void KeyGenSettingsDialog::setStatus(const QString& text, bool success)
{
    statusLabel_->setText(text);
    statusLabel_->setStyleSheet(
        QStringLiteral("padding: 10px 12px; border-radius: 8px; background: %1; color: %2;")
            .arg(success ? QStringLiteral("#ecfdf3") : QStringLiteral("#fef3f2"))
            .arg(success ? QStringLiteral("#166534") : QStringLiteral("#b42318")));
}

void KeyGenSettingsDialog::updateModeUi()
{
    const bool localMode = localModeRadioButton_->isChecked();
    modeStack_->setCurrentIndex(localMode ? 1 : 0);
    if (verifyGroup_ != nullptr)
        verifyGroup_->setVisible(localMode);

    if (localMode)
    {
        modeDescriptionLabel_->setText(
            QStringLiteral("Ключи генерируются локально, а организация и её ID вводятся вручную. Публичный ключ нужен только если ты хочешь проверять ключи локально на этом рабочем месте."));
        modeDescriptionLabel_->setStyleSheet(QStringLiteral("color: #0f766e; font-weight: 600;"));

        const bool hasPrivateKey = !KeyGenConfig::NormalizeKeyMaterial(privateKeyEdit_->toPlainText()).isEmpty();
        localModeWarningLabel_->setText(
            hasPrivateKey
                ? QStringLiteral("Приватный ключ задан. Локальный режим готов к работе.")
                : QStringLiteral("Чтобы локальный режим работал, задай приватный ключ."));
        localModeWarningLabel_->setStyleSheet(
            QStringLiteral("color: %1;")
                .arg(hasPrivateKey ? QStringLiteral("#475467") : QStringLiteral("#b54708")));
    }
    else
    {
        modeDescriptionLabel_->setText(
            QStringLiteral("Основной сценарий: справочник организаций и проверка ключей идут через API. Публичный ключ на рабочем месте для этого режима не нужен."));
        modeDescriptionLabel_->setStyleSheet(QStringLiteral("color: #1d4ed8; font-weight: 600;"));
        localModeWarningLabel_->clear();
    }
}

KeyGenConfig KeyGenSettingsDialog::currentConfig() const
{
    KeyGenConfig result;
    result.apiHost = hostEdit_->text().trimmed();
    result.apiPort = portSpin_->value();
    result.apiUseHttps = httpsCheck_->isChecked();
    result.localGenerationMode = localModeRadioButton_->isChecked();
    result.apiToken = tokenEdit_->text().trimmed();
    result.publicKey = KeyGenConfig::NormalizeKeyMaterial(publicKeyEdit_->toPlainText());
    result.privateKey = KeyGenConfig::NormalizeKeyMaterial(privateKeyEdit_->toPlainText());
    return result;
}

KeyGenConfig KeyGenSettingsDialog::config() const
{
    return currentConfig();
}
} // namespace app::keygen
