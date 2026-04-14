#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCursor>
#include <QInputDialog>
#include <QJsonArray>
#include <QDateTime>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QTimeZone>

#include "app/core/utf8text.h"
#include "keygenbuildprofile.h"
#if defined(SGITEM_KEYGEN_TEST_BUILD)
#include "keygen.h"
#endif
#include "requester.h"
#include "tokenmanagementdialog.h"

namespace app::keygen
{
namespace
{
QString windowTitleText()
{
    return app::core::utf8::u8s(buildprofile::kWindowTitle);
}

QString modeBadgeText()
{
    return app::core::utf8::u8s(buildprofile::kModeBadgeText);
}

QString checkedKeyMessage(const ParsedKeyDetails& details)
{
    QString message = app::core::utf8::u8s(
                          u8"Организация: %1\r\n"
                          u8"ID организации: %2\r\n"
                          u8"ID машины: %3")
                          .arg(details.organisationName)
                          .arg(details.organisationId)
                          .arg(details.hwid);
    if (!details.expireDate.isEmpty())
        message.append(app::core::utf8::u8s(u8"\r\nДата истечения: %1").arg(details.expireDate));
    if (details.generatedUtc > 0)
    {
        const QDateTime generatedAt = QDateTime::fromSecsSinceEpoch(details.generatedUtc, QTimeZone::UTC);
        message.append(
            app::core::utf8::u8s(u8"\r\nСгенерирован UTC: %1").arg(generatedAt.toString(QStringLiteral("dd-MM-yyyy HH:mm:ss"))));
    }
    return message;
}
} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , ui_(new Ui::MainWindow)
    , database_(this)
{
    ui_->setupUi(this);
    setWindowTitle(windowTitleText());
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

    if constexpr (buildprofile::kUsesEmbeddedKeys)
    {
        ui_->pushButton->setText(QStringLiteral("Сгенерировать"));
        ui_->addKeyToDbButton->setVisible(false);
    }
    else
    {
        ui_->pushButton->setText(QStringLiteral("Запросить ключ"));
    }
}

void MainWindow::setupConnections()
{
    connect(ui_->lineOrg, &QLineEdit::textChanged, this, &MainWindow::handleInputChanged);
    connect(ui_->orgID, &QLineEdit::textChanged, this, &MainWindow::handleInputChanged);
    connect(ui_->lineHWID, &QLineEdit::textChanged, this, &MainWindow::handleInputChanged);
    connect(ui_->lineComment, &QLineEdit::textChanged, this, &MainWindow::updateActionAvailability);
    connect(ui_->checkBox, &QCheckBox::clicked, this, &MainWindow::handleInputChanged);
    connect(ui_->dateEdit, &QDateEdit::dateChanged, this, &MainWindow::handleInputChanged);
    connect(ui_->pushButton, &QPushButton::clicked, this, &MainWindow::onGenerateRequested);
    connect(ui_->addKeyToDbButton, &QPushButton::clicked, this, &MainWindow::addCurrentKeyToDatabase);
    connect(ui_->comboBox, qOverload<int>(&QComboBox::currentIndexChanged), this, &MainWindow::onProfileChanged);
    connect(ui_->checkKeyButton, &QPushButton::clicked, this, &MainWindow::onCheckClipboardKeyClicked);
    connect(ui_->copyKeyButton, &QPushButton::clicked, this, &MainWindow::onCopyKeyClicked);
    connect(ui_->checkBox, &QCheckBox::checkStateChanged, this, [this](Qt::CheckState) {
        handleInputChanged();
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
        handleInputChanged();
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
    if constexpr (!buildprofile::kUsesServerApi)
        return;

    if (!validateApiReady(QStringLiteral("\u0434\u043e\u0431\u0430\u0432\u043b\u0435\u043d\u0438\u044f \u043a\u043b\u044e\u0447\u0430 \u0432 \u0431\u0430\u0437\u0443")))
        return;
    if (!validateGenerationReady())
        return;
    if (selectedOrganisationRow() < 0)
        return;

    database_.addKey(keyGenerationFormController_.buildKeyInfo());
}


void MainWindow::handleOptionsChanged()
{
    ui_->comboBox->blockSignals(true);
    ui_->comboBox->setCurrentIndex(0);
    ui_->comboBox->blockSignals(false);
    handleInputChanged();
}

void MainWindow::handleInputChanged()
{
    if constexpr (buildprofile::kUsesEmbeddedKeys)
    {
        generateKey();
    }
    else
    {
        keyGenerationFormController_.setCopyEnabled(false);
        keyGenerationFormController_.setAddToDbEnabled(false);
        keyGenerationFormController_.clearGeneratedKey();
        updateActionAvailability();
    }
}

void MainWindow::onGenerateRequested()
{
    if (!keyGenerationFormController_.isInputReady())
    {
        keyGenShellController_.showError(ui_->statusBar, keyGenerationFormController_.inputValidationError());
        return;
    }

    generateKey();
}

void MainWindow::generateKey()
{
    if constexpr (buildprofile::kUsesEmbeddedKeys)
        generateKeyLocally();
    else
        generateKeyViaApi();
}

void MainWindow::generateKeyLocally()
{
#if defined(SGITEM_KEYGEN_TEST_BUILD)
    if (!keyGenerationFormController_.isInputReady())
    {
        keyGenerationFormController_.setCopyEnabled(false);
        keyGenerationFormController_.setAddToDbEnabled(false);
        keyGenerationFormController_.clearGeneratedKey();
        updateActionAvailability();
        return;
    }

    const KeyBuildRequest request = keyGenerationFormController_.buildRequest();
    KeyGenerator generator;
    generator.SetCapabilitiesMask(request.capabilitiesMask);
    generator.SetOrganisationName(request.organisationName);
    generator.SetOrganisationID(request.organisationId);
    generator.SetHWID(request.hwid);
    generator.SetExpireDate(request.expireDate);

    QString error;
    const QString generatedKey = generator.BuildKey(&error);
    if (generatedKey.isEmpty())
    {
        keyGenShellController_.showError(ui_->statusBar, error);
        keyGenerationFormController_.setCopyEnabled(false);
        keyGenerationFormController_.clearGeneratedKey();
        updateActionAvailability();
        return;
    }

    keyGenerationFormController_.setGeneratedKey(generatedKey);
    keyGenerationFormController_.setCheckEnabled(canCheckClipboardKeys());
    keyGenerationFormController_.setCopyEnabled(true);
    keyGenShellController_.showNotice(ui_->statusBar, KeyGenShellController::Notice::KeyReady);
    updateActionAvailability();
#endif
}

void MainWindow::generateKeyViaApi()
{
    if (!validateApiReady(QStringLiteral("генерации ключа")))
        return;

    if (!keyGenerationFormController_.isInputReady())
    {
        keyGenerationFormController_.setCopyEnabled(false);
        keyGenerationFormController_.setAddToDbEnabled(false);
        keyGenerationFormController_.clearGeneratedKey();
        updateActionAvailability();
        return;
    }

    if (!apiBuildKeyAvailable_)
    {
        keyGenShellController_.showError(ui_->statusBar, QStringLiteral("Сервер не разрешает выпуск ключей"));
        return;
    }

    ++buildKeyRequestId_;
    const int requestId = buildKeyRequestId_;

    keyGenerationFormController_.setGenerateEnabled(false);
    keyGenerationFormController_.setCopyEnabled(false);
    keyGenerationFormController_.setAddToDbEnabled(false);

    database_.buildKey(
        keyGenerationFormController_.buildRequest(),
        [this, requestId](const QString& encodedKey) {
            if (requestId != buildKeyRequestId_)
                return;

            keyGenerationFormController_.setGeneratedKey(encodedKey);
            keyGenerationFormController_.setCopyEnabled(true);
            keyGenShellController_.showNotice(ui_->statusBar, KeyGenShellController::Notice::KeyReady);
            updateActionAvailability();
        },
        [this, requestId](const QString& reason) {
            if (requestId != buildKeyRequestId_)
                return;

            keyGenerationFormController_.clearGeneratedKey();
            keyGenerationFormController_.setCopyEnabled(false);
            keyGenerationFormController_.setAddToDbEnabled(false);
            keyGenShellController_.showError(ui_->statusBar, reason);
            updateActionAvailability();
        });
}

void MainWindow::onProfileChanged(int index)
{
    if (index == 0)
        return;

    keyGenerationFormController_.applyProfileSelection(index);
    handleInputChanged();
}


void MainWindow::onCheckClipboardKeyClicked()
{
    QString error;
    const QString keyPayload = KeyGenerationFormController::extractKeyPayload(QApplication::clipboard()->text(), &error);
    if (keyPayload.isEmpty())
    {
        keyGenShellController_.showError(ui_->statusBar, error);
        return;
    }

    if constexpr (buildprofile::kUsesEmbeddedKeys)
    {
#if defined(SGITEM_KEYGEN_TEST_BUILD)
        KeyGenerator generator;
        if (!generator.ParseKey(keyPayload, &error))
        {
            keyGenShellController_.showError(ui_->statusBar, error);
            return;
        }

        ParsedKeyDetails details;
        details.organisationName = generator.GetOrganisationName();
        details.organisationId = generator.GetOrganisationID();
        details.hwid = generator.GetHWID();
        details.expireDate = generator.GetExpireDate();
        details.capabilitiesMask = generator.GetCapabilitiesMask();
        showCheckedKeyDetails(details);
#endif
        return;
    }

    if (!validateApiReady(QStringLiteral("проверки ключа")))
        return;
    if (!apiCheckKeyAvailable_)
    {
        keyGenShellController_.showError(ui_->statusBar, QStringLiteral("Сервер не настроен для проверки ключей"));
        return;
    }

    ++checkKeyRequestId_;
    const int requestId = checkKeyRequestId_;
    keyGenerationFormController_.setCheckEnabled(false);

    database_.checkKey(
        keyPayload,
        [this, requestId](const ParsedKeyDetails& details) {
            if (requestId != checkKeyRequestId_)
                return;

            showCheckedKeyDetails(details);
            updateActionAvailability();
        },
        [this, requestId](const QString& reason) {
            if (requestId != checkKeyRequestId_)
                return;

            keyGenShellController_.showError(ui_->statusBar, reason);
            updateActionAvailability();
        });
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
    apiAdminAvailable_ = false;
    apiBuildKeyAvailable_ = buildprofile::kUsesEmbeddedKeys;
    apiCheckKeyAvailable_ = buildprofile::kUsesEmbeddedKeys;
    updateManageTokensVisibility();
    refreshApiCapabilities();
    refreshOperatingModeUi();

    keyGenShellController_.applyConfig({
        &config_,
        &database_,
        ui_->statusBar,
        reloadData,
        [this]() { clearOrganisationState(); },
        [this]() { database_.readOrganisations(); },
        [this]() { handleInputChanged(); },
        [this]() { updateActionAvailability(); }
    });
}

void MainWindow::refreshApiCapabilities()
{
    ++adminCapabilityRequestId_;
    const int requestId = adminCapabilityRequestId_;

    apiAdminAvailable_ = false;
    apiBuildKeyAvailable_ = buildprofile::kUsesEmbeddedKeys;
    apiCheckKeyAvailable_ = buildprofile::kUsesEmbeddedKeys;
    updateManageTokensVisibility();
    updateActionAvailability();
    updateModeBanner();

    if constexpr (!buildprofile::kUsesServerApi)
        return;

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
            const QJsonObject result = obj.value("result").toObject();
            const QJsonArray scopes = result.value("actor").toObject().value("scopes").toArray();
            const QJsonObject capabilities = result.value("capabilities").toObject();
            for (const QJsonValue& scopeValue : scopes)
            {
                if (scopeValue.toString() == QStringLiteral("admin"))
                {
                    hasAdminScope = true;
                    break;
                }
            }

            apiAdminAvailable_ = hasAdminScope;
            apiBuildKeyAvailable_ = capabilities.value(QStringLiteral("buildKey")).toBool();
            apiCheckKeyAvailable_ = capabilities.value(QStringLiteral("checkKey")).toBool();
            updateManageTokensVisibility();
            updateActionAvailability();
            updateModeBanner();
        },
        [this, requester, requestId](const QJsonObject&) {
            requester->deleteLater();
            if (requestId != adminCapabilityRequestId_)
                return;

            apiAdminAvailable_ = false;
            apiBuildKeyAvailable_ = false;
            apiCheckKeyAvailable_ = false;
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

    const bool visible = buildprofile::kUsesServerApi && apiAdminAvailable_;
    manageTokensAction_->setVisible(visible);
    manageTokensAction_->setEnabled(visible);
}

void MainWindow::refreshOperatingModeUi()
{
    const bool localMode = buildprofile::kUsesEmbeddedKeys;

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
    ui_->addKeyToDbButton->setVisible(buildprofile::kUsesServerApi);

    setFixedSize(localMode ? localWindowSize_ : fullWindowSize_);
    updateModeBanner();
    updateMenuActionsVisibility();
    updateActionAvailability();
}

void MainWindow::updateModeBanner()
{
    if (ui_ == nullptr)
        return;

    const bool localMode = buildprofile::kUsesEmbeddedKeys;
    ui_->modeBannerFrame->setVisible(localMode);
    if (!localMode)
        return;

    ui_->modeBadgeLabel->setText(modeBadgeText());
    ui_->modeBadgeLabel->setStyleSheet(
        QStringLiteral("QLabel { background:#FFF3CD; color:#8A5A00; border:1px solid #F2D48A; border-radius:8px; padding:4px 10px; font-weight:600; }"));
}

void MainWindow::updateMenuActionsVisibility()
{
    const bool showApiMenus = buildprofile::kUsesServerApi;

    if (refreshOrganisationsAction_ != nullptr)
    {
        refreshOrganisationsAction_->setVisible(showApiMenus);
        refreshOrganisationsAction_->setEnabled(showApiMenus);
    }

    if (exportVisibleKeysAction_ != nullptr)
    {
        exportVisibleKeysAction_->setVisible(showApiMenus);
        exportVisibleKeysAction_->setEnabled(showApiMenus);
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
    handleInputChanged();
}

void MainWindow::showCheckedKeyDetails(const ParsedKeyDetails& details)
{
    QMessageBox::information(
        this,
        app::core::utf8::u8s(u8"Генератор"),
        checkedKeyMessage(details),
        QMessageBox::Ok);
}

bool MainWindow::canCheckClipboardKeys() const
{
    return buildprofile::kUsesEmbeddedKeys || (config_.canUseApi() && apiCheckKeyAvailable_);
}


void MainWindow::updateActionAvailability()
{
    keyGenerationFormController_.setCopyEnabled(keyGenerationFormController_.hasGeneratedKey());
    keyGenerationFormController_.setCheckEnabled(canCheckClipboardKeys());
    const bool canGenerate = buildprofile::kUsesEmbeddedKeys
        ? true
        : config_.canUseApi() && apiBuildKeyAvailable_ && keyGenerationFormController_.isInputReady();
    keyGenerationFormController_.setGenerateEnabled(canGenerate);
    keyGenerationFormController_.setAddToDbEnabled(
        buildprofile::kUsesServerApi &&
        database_.isConfigured() &&
        selectedOrganisationRow() >= 0 &&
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



