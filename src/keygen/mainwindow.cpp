#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCursor>
#include <QInputDialog>
#include <QJsonArray>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QStyle>
#include <QStyleOptionViewItem>

#include "requester.h"
#include "tokenmanagementdialog.h"

namespace app::keygen
{

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , ui_(new Ui::MainWindow)
    , database_(this)
{
    ui_->setupUi(this);
    fullWindowSize_ = size();
    localWindowSize_ = QSize(ui_->plainTextEdit->geometry().right() + 12, fullWindowSize_.height());

    setupFilters();
    setupForm();
    initOrganisationTable();
    initKeyTable();
    setupMenu();

    setupDatabaseCallbacks();
    setupConnections();
    ui_->dateEdit->setDate(QDate::currentDate().addYears(1));

    config_ = KeyGenConfig::Load();
    applyConfig(true);
}

MainWindow::~MainWindow()
{
    delete ui_;
}

void MainWindow::setupForm()
{
    keyGenerationFormController_.bind({
        .lineOrg = ui_->lineOrg,
        .orgId = ui_->orgID,
        .lineHwid = ui_->lineHWID,
        .lineComment = ui_->lineComment,
        .generatedKey = ui_->plainTextEdit,
        .optionsTable = ui_->tableWidget,
        .profileCombo = ui_->comboBox,
        .expireCheckBox = ui_->checkBox,
        .expireDateEdit = ui_->dateEdit,
        .generateButton = ui_->pushButton,
        .checkKeyButton = ui_->checkKeyButton,
        .copyKeyButton = ui_->copyKeyButton,
        .addKeyToDbButton = ui_->addKeyToDbButton,
    });
    keyGenerationFormController_.initializeFormUi();

    const QRegularExpression re(
        QStringLiteral("^(0|[1-9][0-9]{0,3}|[1-5][0-9]{4}|6[0-4][0-9]{3}|65[0-4][0-9]{2}|655[0-2][0-9]|6553[0-5])$"));
    ui_->orgID->setValidator(new QRegularExpressionValidator(re, this));
    ui_->tableView->setToolTip(QStringLiteral("Список организаций"));
    ui_->keyLogTableView->setToolTip(QStringLiteral("Список ключей выбранной организации"));
}

void MainWindow::setupConnections()
{
    connect(ui_->lineOrg, &QLineEdit::textChanged, this, &MainWindow::generateKey);
    connect(ui_->orgID, &QLineEdit::textChanged, this, &MainWindow::generateKey);
    connect(ui_->lineHWID, &QLineEdit::textChanged, this, &MainWindow::generateKey);
    connect(ui_->lineComment, &QLineEdit::textChanged, this, &MainWindow::updateActionAvailability);
    connect(ui_->checkBox, &QCheckBox::clicked, this, &MainWindow::generateKey);
    connect(ui_->dateEdit, &QDateEdit::dateChanged, this, &MainWindow::generateKey);
    connect(ui_->pushButton, &QPushButton::clicked, this, &MainWindow::generateKey);
    connect(ui_->addKeyToDbButton, &QPushButton::clicked, this, &MainWindow::addCurrentKeyToDatabase);
    connect(ui_->comboBox, qOverload<int>(&QComboBox::currentIndexChanged), this, &MainWindow::onProfileChanged);
    connect(ui_->checkKeyButton, &QPushButton::clicked, this, &MainWindow::onCheckClipboardKeyClicked);
    connect(ui_->copyKeyButton, &QPushButton::clicked, this, &MainWindow::onCopyKeyClicked);
    connect(ui_->checkBox, &QCheckBox::checkStateChanged, this, [this](Qt::CheckState state) {
        ui_->dateEdit->setEnabled(state == Qt::Checked);
        generateKey();
    });
    connect(ui_->tableWidget, &QTableWidget::clicked, this, [this](const QModelIndex& index) {
        auto* item = ui_->tableWidget->item(index.row(), KeyGenerationFormController::kOptionTextColumn);
        if (item == nullptr)
            return;
        const QPoint viewportPos = ui_->tableWidget->viewport()->mapFromGlobal(QCursor::pos());
        if (isOptionCheckboxHit(index, viewportPos))
            return;
        item->setCheckState(item->checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked);
    });
    connect(ui_->tableWidget, &QTableWidget::cellChanged, this, &MainWindow::handleOptionsChanged);
}

void MainWindow::setupDatabaseCallbacks()
{
    database_.onReadOrganisationsFinished = [this]() { handleOrganisationsRead(); };
    database_.onReadKeysFinished = [this]() { handleKeysRead(); };
    database_.onOrgSuccess = [this]() {
        keyGenShellController_.showNotice(ui_->statusBar, KeyGenShellController::Notice::OrganisationActionDone);
        if (database_.isConfigured())
            database_.readOrganisations();
    };
    database_.onKeySuccess = [this]() {
        const int organisationRow = selectedOrganisationRow();
        keyGenShellController_.showNotice(ui_->statusBar, KeyGenShellController::Notice::KeyActionDone);
        if (organisationRow >= 0 && organisationRow < static_cast<int>(database_.organisations().size()))
        {
            database_.readKeys(database_.organisations().at(organisationRow).ID);
        }
        else
        {
            clearKeyTable();
        }
    };
    database_.onErrorConnect = [this]() {
        keyGenShellController_.showNotice(ui_->statusBar, KeyGenShellController::Notice::NetworkNoResponse);
        updateActionAvailability();
    };
    database_.onError = [this](const QString& reason) {
        keyGenShellController_.showError(ui_->statusBar, reason);
        updateActionAvailability();
    };
}

void MainWindow::setupFilters()
{
    organisationFilterEdit_ = new QLineEdit(ui_->centralWidget);
    organisationFilterEdit_->setPlaceholderText(QStringLiteral("Поиск по организациям"));
    organisationFilterEdit_->setClearButtonEnabled(true);
    organisationFilterEdit_->setGeometry(530, 10, 371, 24);
    ui_->tableView->setGeometry(530, 38, 371, 123);

    keyFilterEdit_ = new QLineEdit(ui_->centralWidget);
    keyFilterEdit_->setPlaceholderText(QStringLiteral("Поиск по ключам"));
    keyFilterEdit_->setClearButtonEnabled(true);
    keyFilterEdit_->setGeometry(530, 170, 371, 24);
    ui_->keyLogTableView->setGeometry(530, 198, 371, 153);

}

void MainWindow::initOrganisationTable()
{
    organisationListController_.setup(ui_->tableView, organisationFilterEdit_, this);
    organisationListController_.onSelectionChanged = [this](int row) {
        if (row < 0 || row >= static_cast<int>(database_.organisations().size()))
            return;

        const auto& organisation = database_.organisations().at(row);
        if (validateApiReady(QStringLiteral("загрузки ключей")))
            database_.readKeys(organisation.ID);
        ui_->orgID->setText(QString::number(organisation.ID));
        ui_->lineOrg->setText(organisation.Name);
        ui_->lineHWID->clear();
        ui_->lineComment->clear();
        generateKey();
    };
    organisationListController_.onAddRequested = [this]() {
        if (!validateApiReady(QStringLiteral("добавления организации")))
            return;

        bool ok = false;
        const QString name = QInputDialog::getText(this,
                                                   QStringLiteral("Добавить организацию"),
                                                   QStringLiteral("Название организации:"),
                                                   QLineEdit::Normal,
                                                   QStringLiteral("ООО Рога и Копыта"),
                                                   &ok).trimmed();
        if (ok && !name.isEmpty())
            database_.addOrganisation(name);
    };
    organisationListController_.onRefreshRequested = [this]() {
        if (!validateApiReady(QStringLiteral("обновления списка организаций")))
            return;
        database_.readOrganisations();
    };
    organisationListController_.onDeleteRequested = [this](int row) {
        if (!validateApiReady(QStringLiteral("удаления организации")))
            return;
        if (row >= 0 && row < static_cast<int>(database_.organisations().size()))
            database_.deleteOrganisation(database_.organisations().at(row).ID);
    };
}

void MainWindow::initKeyTable()
{
    keyListController_.setup(ui_->keyLogTableView, keyFilterEdit_, this);
    keyListController_.onRowActivated = [this](int sourceRow) {
        fillFormFromKeyRow(sourceRow);
    };
    keyListController_.onRefreshRequested = [this]() {
        const int organisationRow = selectedOrganisationRow();
        if (organisationRow < 0 || organisationRow >= static_cast<int>(database_.organisations().size()))
            return;
        if (!validateApiReady(QStringLiteral("обновления списка ключей")))
            return;
        database_.readKeys(database_.organisations().at(organisationRow).ID);
    };
    keyListController_.onExportRequested = [this]() {
        exportVisibleKeysToCsv();
    };
    keyListController_.onReissueRequested = [this](int sourceRow) {
        if (sourceRow < 0 || sourceRow >= static_cast<int>(database_.keys().size()))
            return;
        if (!validateApiReady(QStringLiteral("перевыпуска ключа")))
            return;

        bool ok = false;
        const QString comment = QInputDialog::getText(
            this,
            QStringLiteral("Перевыпуск ключа"),
            QStringLiteral("Комментарий к перевыпуску:"),
            QLineEdit::Normal,
            QStringLiteral("Перевыпуск ключа #%1").arg(database_.keys().at(sourceRow).KeyID),
            &ok);
        if (!ok)
            return;
        fillFormFromKeyRow(sourceRow);
        generateKey();
        database_.reissueKey(database_.keys().at(sourceRow).KeyID, comment);
    };
    keyListController_.onRestoreRequested = [this](int sourceRow) {
        if (sourceRow < 0 || sourceRow >= static_cast<int>(database_.keys().size()))
            return;
        if (!validateApiReady(QStringLiteral("восстановления ключа")))
            return;
        database_.restoreKey(database_.keys().at(sourceRow).KeyID);
    };
    keyListController_.onRevokeRequested = [this](int sourceRow) {
        if (sourceRow < 0 || sourceRow >= static_cast<int>(database_.keys().size()))
            return;
        if (!validateApiReady(QStringLiteral("отзыва ключа")))
            return;

        bool ok = false;
        const QString reason = QInputDialog::getText(
            this,
            QStringLiteral("Отзыв ключа"),
            QStringLiteral("Причина отзыва:"),
            QLineEdit::Normal,
            QStringLiteral("Отозван оператором"),
            &ok).trimmed();
        if (!ok || reason.isEmpty())
            return;
        database_.revokeKey(database_.keys().at(sourceRow).KeyID, reason);
    };
    keyListController_.onDeleteRequested = [this](int sourceRow) {
        if (sourceRow < 0 || sourceRow >= static_cast<int>(database_.keys().size()))
            return;
        if (!validateApiReady(QStringLiteral("удаления записи ключа")))
            return;
        database_.deleteKey(database_.keys().at(sourceRow).KeyID);
    };
}

void MainWindow::handleKeysRead()
{
    keyListController_.populate(database_.keys());
    updateActionAvailability();
}

void MainWindow::handleOrganisationsRead()
{
    clearKeyTable();
    organisationListController_.populate(database_.organisations());
    updateActionAvailability();
}

void MainWindow::addCurrentKeyToDatabase()
{
    if (!validateApiReady(QStringLiteral("\u0434\u043e\u0431\u0430\u0432\u043b\u0435\u043d\u0438\u044f \u043a\u043b\u044e\u0447\u0430 \u0432 \u0431\u0430\u0437\u0443")))
        return;
    if (!validateGenerationReady())
        return;
    if (!config_.usesLocalGenerationMode() && selectedOrganisationRow() < 0)
        return;

    database_.addKey(keyGenerationFormController_.buildKeyInfo());
}


void MainWindow::handleOptionsChanged()
{
    ui_->comboBox->blockSignals(true);
    ui_->comboBox->setCurrentIndex(0);
    ui_->comboBox->blockSignals(false);
    generateKey();
}

void MainWindow::generateKey()
{
    const auto result = keyGenerationFormController_.generate(config_);
    if (!result.configValid) {
        keyGenShellController_.showError(ui_->statusBar, result.error);
        keyGenerationFormController_.setCopyEnabled(false);
        keyGenerationFormController_.setAddToDbEnabled(false);
        keyGenerationFormController_.clearGeneratedKey();
        keyGenerationFormController_.setCheckEnabled(canCheckClipboardKeys());
        keyGenerationFormController_.setGenerateEnabled(false);
        return;
    }

    keyGenerationFormController_.setGenerateEnabled(true);

    if (!result.inputValid) {
        keyGenerationFormController_.setCopyEnabled(false);
        keyGenerationFormController_.setAddToDbEnabled(false);
        keyGenerationFormController_.clearGeneratedKey();
        keyGenerationFormController_.setCheckEnabled(canCheckClipboardKeys());
        updateActionAvailability();
        return;
    }

    if (result.generatedKey.isEmpty()) {
        keyGenShellController_.showError(ui_->statusBar, result.error);
        keyGenerationFormController_.setCopyEnabled(false);
        keyGenerationFormController_.setAddToDbEnabled(false);
        keyGenerationFormController_.clearGeneratedKey();
        keyGenerationFormController_.setCheckEnabled(canCheckClipboardKeys());
        return;
    }

    keyGenerationFormController_.setGeneratedKey(result.generatedKey);
    keyGenerationFormController_.setCheckEnabled(canCheckClipboardKeys());
    keyGenerationFormController_.setCopyEnabled(true);
    keyGenShellController_.showNotice(ui_->statusBar, KeyGenShellController::Notice::KeyReady);
    updateActionAvailability();
}


void MainWindow::onProfileChanged(int index)
{
    if (index == 0)
        return;

    keyGenerationFormController_.applyProfileSelection(index);
    generateKey();
}


void MainWindow::onCheckClipboardKeyClicked()
{
    const QString checkError = config_.checkValidationError();
    if (!checkError.isEmpty()) {
        keyGenShellController_.showError(ui_->statusBar, checkError);
        return;
    }

    if (!config_.usesLocalGenerationMode())
    {
        QString keyPayloadError;
        const QString keyPayload =
            KeyGenerationFormController::extractKeyPayload(QApplication::clipboard()->text(), &keyPayloadError);
        if (keyPayload.isEmpty())
        {
            keyGenShellController_.showError(ui_->statusBar, keyPayloadError);
            return;
        }

        checkClipboardKeyViaApi(keyPayload);
        return;
    }

    const auto result = keyGenerationFormController_.checkClipboardKey(QApplication::clipboard()->text(), config_);
    if (!result.success || !result.details.has_value()) {
        keyGenShellController_.showError(ui_->statusBar, result.error);
        return;
    }

    showCheckedKeyDetails(result.details.value());
}


void MainWindow::onCopyKeyClicked()
{
    keyGenerationFormController_.copyGeneratedKeyToClipboard();
    keyGenShellController_.showNotice(ui_->statusBar, KeyGenShellController::Notice::KeyCopied);
}


void MainWindow::setupMenu()
{
    const auto menuHandles = keyGenShellController_.setupMenu({
        this,
        menuBar(),
        [this]() { openSettings(); },
        [this]() { openTokenManagement(); },
        [this]() {
            if (!validateApiReady(QStringLiteral("обновления списка организаций")))
                return;
            database_.readOrganisations();
        },
        [this]() { exportVisibleKeysToCsv(); }
    });
    manageTokensAction_ = menuHandles.manageTokensAction;
    refreshOrganisationsAction_ = menuHandles.refreshOrganisationsAction;
    exportVisibleKeysAction_ = menuHandles.exportVisibleKeysAction;
    updateMenuActionsVisibility();
    updateManageTokensVisibility();
}

void MainWindow::openSettings()
{
    keyGenShellController_.openSettingsDialog({
        this,
        &config_,
        ui_->statusBar,
        [this](bool reloadData) { applyConfig(reloadData); }
    });
}

void MainWindow::openTokenManagement()
{
    if (!apiAdminAvailable_)
    {
        keyGenShellController_.showError(ui_->statusBar, QStringLiteral("Текущий токен не имеет admin-прав"));
        return;
    }
    if (!validateApiReady(QStringLiteral("управления токенами API")))
        return;

    TokenManagementDialog dialog(config_.requesterSettings(), this);
    dialog.exec();
}

void MainWindow::applyConfig(bool reloadData)
{
    const bool localMode = config_.usesLocalGenerationMode();
    if (localGenerationModeActive_ && !localMode)
    {
        ui_->lineOrg->clear();
        ui_->orgID->clear();
        ui_->lineHWID->clear();
        ui_->lineComment->clear();
        keyGenerationFormController_.clearGeneratedKey();
    }

    apiAdminAvailable_ = false;
    apiKeyCheckAvailable_ = false;
    updateManageTokensVisibility();
    refreshApiCapabilities();
    refreshOperatingModeUi();
    localGenerationModeActive_ = localMode;

    keyGenShellController_.applyConfig({
        &config_,
        &database_,
        ui_->statusBar,
        localMode,
        reloadData,
        [this]() { clearOrganisationState(); },
        [this]() { database_.readOrganisations(); },
        [this]() { generateKey(); },
        [this]() { updateActionAvailability(); }
    });
}

void MainWindow::refreshApiCapabilities()
{
    ++adminCapabilityRequestId_;
    const int requestId = adminCapabilityRequestId_;

    apiAdminAvailable_ = false;
    apiKeyCheckAvailable_ = false;
    updateManageTokensVisibility();
    updateActionAvailability();
    updateModeBanner();

    if (!config_.canUseApi())
        return;

    auto* requester = new Requester(this);
    requester->setConnectionSettings(config_.requesterSettings());
    requester->sendRequest(
        QStringLiteral("ping"),
        [this, requester, requestId](const QJsonObject& obj) {
            requester->deleteLater();
            if (requestId != adminCapabilityRequestId_)
                return;

            bool hasAdminScope = false;
            const QJsonArray scopes = obj.value("result").toObject().value("actor").toObject().value("scopes").toArray();
            for (const QJsonValue& scopeValue : scopes)
            {
                if (scopeValue.toString() == QStringLiteral("admin"))
                {
                    hasAdminScope = true;
                    break;
                }
            }

            apiAdminAvailable_ = hasAdminScope;
            apiKeyCheckAvailable_ = obj.value("result")
                                        .toObject()
                                        .value("capabilities")
                                        .toObject()
                                        .value("checkKey")
                                        .toBool(false);
            updateManageTokensVisibility();
            updateActionAvailability();
            updateModeBanner();
        },
        [this, requester, requestId](const QJsonObject&) {
            requester->deleteLater();
            if (requestId != adminCapabilityRequestId_)
                return;

            apiAdminAvailable_ = false;
            apiKeyCheckAvailable_ = false;
            updateManageTokensVisibility();
            updateActionAvailability();
            updateModeBanner();
        },
        Requester::Type::Get);
}

void MainWindow::updateManageTokensVisibility()
{
    if (manageTokensAction_ == nullptr)
        return;

    manageTokensAction_->setVisible(apiAdminAvailable_);
    manageTokensAction_->setEnabled(apiAdminAvailable_);
}

void MainWindow::refreshOperatingModeUi()
{
    const bool localMode = config_.usesLocalGenerationMode();

    ui_->lineOrg->setReadOnly(!localMode);
    ui_->orgID->setReadOnly(!localMode);
    ui_->lineOrg->setAlignment(localMode ? Qt::AlignLeft | Qt::AlignVCenter : Qt::AlignCenter);
    ui_->orgID->setAlignment(localMode ? Qt::AlignLeft | Qt::AlignVCenter : Qt::AlignCenter);

    if (organisationFilterEdit_ != nullptr)
        organisationFilterEdit_->setVisible(!localMode);
    if (keyFilterEdit_ != nullptr)
        keyFilterEdit_->setVisible(!localMode);

    ui_->tableView->setVisible(!localMode);
    ui_->keyLogTableView->setVisible(!localMode);

    setFixedSize(localMode ? localWindowSize_ : fullWindowSize_);
    updateModeBanner();
    updateMenuActionsVisibility();
    updateActionAvailability();
}

void MainWindow::updateModeBanner()
{
    if (ui_ == nullptr)
        return;

    const bool localMode = config_.usesLocalGenerationMode();
    const QString badgeText = localMode
        ? QStringLiteral("Локальный режим")
        : QStringLiteral("API-режим");
    const QString badgeStyle = localMode
        ? QStringLiteral("QLabel { background:#FFF3CD; color:#8A5A00; border:1px solid #F2D48A; border-radius:10px; padding:4px 10px; font-weight:600; }")
        : QStringLiteral("QLabel { background:#E8F1FF; color:#1E4A8D; border:1px solid #BFD5FF; border-radius:10px; padding:4px 10px; font-weight:600; }");

    QString hintText;
    if (localMode)
    {
        hintText = QStringLiteral(
            "Ключ выпускается локально по приватному ключу. Список организаций и журнал ключей скрыты.");
        if (!config_.canCheckKeysLocally())
        {
            hintText.append(
                QStringLiteral(" Для локальной проверки ключей задай публичный ключ в настройках."));
        }
    }
    else
    {
        hintText = QStringLiteral(
            "Работа через API: можно загружать организации, видеть журнал ключей и использовать серверную проверку.");
        if (config_.canUseApi() && !apiKeyCheckAvailable_)
        {
            hintText.append(
                QStringLiteral(" Проверка ключей на сервере пока недоступна: задай key_public на web-стороне."));
        }
    }

    ui_->modeBadgeLabel->setText(badgeText);
    ui_->modeBadgeLabel->setStyleSheet(badgeStyle);
    ui_->modeHintLabel->setText(hintText);
}

void MainWindow::updateMenuActionsVisibility()
{
    const bool localMode = config_.usesLocalGenerationMode();

    if (refreshOrganisationsAction_ != nullptr)
    {
        refreshOrganisationsAction_->setVisible(!localMode);
        refreshOrganisationsAction_->setEnabled(!localMode);
    }

    if (exportVisibleKeysAction_ != nullptr)
    {
        exportVisibleKeysAction_->setVisible(!localMode);
        exportVisibleKeysAction_->setEnabled(!localMode);
    }
}

void MainWindow::clearOrganisationState()
{
    keyGenShellController_.clearOrganisationState({
        &organisationListController_,
        &keyListController_,
        [this]() { updateActionAvailability(); }
    });
}

void MainWindow::clearKeyTable()
{
    keyGenShellController_.clearKeyTable({
        &keyListController_,
        [this]() { updateActionAvailability(); }
    });
}

void MainWindow::exportVisibleKeysToCsv()
{
    keyGenShellController_.exportVisibleKeysToCsv({
        this,
        ui_->statusBar,
        &keyListController_,
        &database_.keys(),
        ui_->lineOrg
    });
}

void MainWindow::fillFormFromKeyRow(int sourceRow)
{
    if (sourceRow < 0 || sourceRow >= static_cast<int>(database_.keys().size()))
        return;

    keyGenerationFormController_.fillFromKey(database_.keys().at(sourceRow));
    generateKey();
}

void MainWindow::checkClipboardKeyViaApi(const QString& keyPayload)
{
    if (!config_.canCheckKeysViaApi())
    {
        keyGenShellController_.showError(ui_->statusBar, config_.apiValidationError());
        return;
    }
    if (!apiKeyCheckAvailable_)
    {
        keyGenShellController_.showError(
            ui_->statusBar,
            QStringLiteral("На сервере не настроена проверка ключей. Задай key_public в config.local.php."));
        return;
    }

    keyGenerationFormController_.setCheckEnabled(false);
    ui_->statusBar->showMessage(QStringLiteral("Проверка ключа через API..."), 3000);

    auto* requester = new Requester(this);
    requester->setConnectionSettings(config_.requesterSettings());

    QVariantMap data;
    data.insert(QStringLiteral("key"), keyPayload);
    requester->sendRequest(
        QStringLiteral("checkkey"),
        [this, requester](const QJsonObject& obj) {
            requester->deleteLater();

            const QJsonObject result = obj.value("result").toObject();
            KeyGenerationFormController::ParsedKeyDetails details;
            details.organisationName = result.value("organisationName").toString();
            details.organisationId = result.value("organisationId").toInt();
            details.hwid = result.value("hwid").toString();
            details.expireDate = result.value("expireDate").toString();
            showCheckedKeyDetails(details);
            updateActionAvailability();
        },
        [this, requester](const QJsonObject& obj) {
            requester->deleteLater();
            keyGenShellController_.showError(
                ui_->statusBar,
                obj.value("reason").toString(QStringLiteral("Не удалось проверить ключ через API")));
            updateActionAvailability();
        },
        Requester::Type::Post,
        data);
}

void MainWindow::showCheckedKeyDetails(const KeyGenerationFormController::ParsedKeyDetails& details)
{
    QString message = QStringLiteral(
                          "\u041e\u0440\u0433\u0430\u043d\u0438\u0437\u0430\u0446\u0438\u044f: %1\r\n"
                          "ID \u043e\u0440\u0433\u0430\u043d\u0438\u0437\u0430\u0446\u0438\u0438: %2\r\n"
                          "ID \u043c\u0430\u0448\u0438\u043d\u044b: %3")
                          .arg(details.organisationName)
                          .arg(details.organisationId)
                          .arg(details.hwid);
    if (!details.expireDate.isEmpty())
        message.append(QStringLiteral("\r\n\u0414\u0430\u0442\u0430 \u0438\u0441\u0442\u0435\u0447\u0435\u043d\u0438\u044f: %1").arg(details.expireDate));

    QMessageBox::information(this, tr("\u0413\u0435\u043d\u0435\u0440\u0430\u0442\u043e\u0440"), message, QMessageBox::Ok);
}

bool MainWindow::canCheckClipboardKeys() const
{
    if (config_.usesLocalGenerationMode())
        return config_.canCheckKeysLocally();

    return config_.canCheckKeysViaApi() && apiKeyCheckAvailable_;
}


void MainWindow::updateActionAvailability()
{
    keyGenerationFormController_.setCopyEnabled(keyGenerationFormController_.hasGeneratedKey());
    keyGenerationFormController_.setCheckEnabled(canCheckClipboardKeys());
    keyGenerationFormController_.setGenerateEnabled(config_.canGenerateKeys());
    keyGenerationFormController_.setAddToDbEnabled(
        database_.isConfigured() &&
        (config_.usesLocalGenerationMode() || selectedOrganisationRow() >= 0) &&
        keyGenerationFormController_.hasGeneratedKey());
}


bool MainWindow::validateApiReady(const QString& actionName) const
{
    return keyGenShellController_.validateApiReady(actionName, config_, ui_->statusBar);
}

bool MainWindow::validateGenerationReady() const
{
    return keyGenShellController_.validateGenerationReady(config_, ui_->statusBar);
}

int MainWindow::selectedOrganisationRow() const
{
    return organisationListController_.currentSourceRow();
}

bool MainWindow::isOptionCheckboxHit(const QModelIndex& index, const QPoint& viewportPos) const
{
    if (!index.isValid() || ui_ == nullptr || ui_->tableWidget == nullptr)
        return false;

    const QModelIndex optionIndex = ui_->tableWidget->model()->index(
        index.row(),
        KeyGenerationFormController::kOptionTextColumn);
    if (!optionIndex.isValid())
        return false;

    auto* item = ui_->tableWidget->item(index.row(), KeyGenerationFormController::kOptionTextColumn);
    if (item == nullptr)
        return false;

    QStyleOptionViewItem option;
    option.initFrom(ui_->tableWidget);
    option.rect = ui_->tableWidget->visualRect(optionIndex);
    option.features = QStyleOptionViewItem::HasCheckIndicator | QStyleOptionViewItem::HasDisplay;
    option.checkState = item->checkState();
    option.text = item->text();

    const QRect checkRect =
        ui_->tableWidget->style()->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &option, ui_->tableWidget);
    return checkRect.contains(viewportPos);
}

} // namespace app::keygen



