#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QInputDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>

namespace app::keygen
{

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , db(this)
{
    ui->setupUi(this);

    setupFilters();
    TableOrganisationsIni();
    TableKeysIni();
    TableOptionsIni();
    setupMenu();
    keyGenerationFormController_.Bind({
        .lineOrg = ui->lineOrg,
        .orgId = ui->orgID,
        .lineHwid = ui->lineHWID,
        .lineComment = ui->lineComment,
        .generatedKey = ui->plainTextEdit,
        .optionsTable = ui->tableWidget,
        .profileCombo = ui->comboBox,
        .expireCheckBox = ui->checkBox,
        .expireDateEdit = ui->dateEdit,
        .generateButton = ui->pushButton,
        .checkKeyButton = ui->checkKeyButton,
        .copyKeyButton = ui->copyKeyButton,
        .addKeyToDbButton = ui->addKeyToDbButton,
    });

    db.onReadOrgsFinish = [this]() { DBReadOrganisations(); };
    db.onReadKeysFinish = [this]() { DBReadKeys(); };
    db.onOrgSuccess = [this]() {
        keyGenShellController_.ShowNotice(ui->statusBar, KeyGenShellController::Notice::OrganisationActionDone);
        if (db.isConfigured())
            db.ReadOrganisations();
    };
    db.onKeySuccess = [this]() {
        const int organisationRow = selectedOrganisationRow();
        keyGenShellController_.ShowNotice(ui->statusBar, KeyGenShellController::Notice::KeyActionDone);
        if (organisationRow >= 0 && organisationRow < static_cast<int>(db.GetOrganisations().size())) {
            db.ReadKeys(db.GetOrganisations().at(organisationRow).ID);
        } else {
            clearKeyTable();
        }
    };
    db.onErrorConnect = [this]() {
        keyGenShellController_.ShowNotice(ui->statusBar, KeyGenShellController::Notice::NetworkNoResponse);
        updateActionAvailability();
    };
    db.onError = [this](const QString& reason) {
        keyGenShellController_.ShowError(ui->statusBar, reason);
        updateActionAvailability();
    };

    ui->lineOrg->setPlaceholderText(QStringLiteral("Название организации"));
    ui->lineHWID->setPlaceholderText(QStringLiteral("ID машины"));
    ui->plainTextEdit->setPlaceholderText(QStringLiteral("Поле для сгенерированного ключа"));
    ui->orgID->setPlaceholderText(QStringLiteral("ID организации"));
    ui->lineComment->setPlaceholderText(QStringLiteral("Комментарий"));

    const QRegularExpression re(
        QStringLiteral("^(0|[1-9][0-9]{0,3}|[1-5][0-9]{4}|6[0-4][0-9]{3}|65[0-4][0-9]{2}|655[0-2][0-9]|6553[0-5])$"));
    auto* validator = new QRegularExpressionValidator(re, this);
    ui->orgID->setValidator(validator);

    ui->lineOrg->setToolTip(QStringLiteral("Название организации"));
    ui->lineHWID->setToolTip(QStringLiteral("Идентификатор машины для привязки ключа"));
    ui->orgID->setToolTip(QStringLiteral("ID организации"));
    ui->plainTextEdit->setToolTip(QStringLiteral("Текст сгенерированного ключа"));
    ui->tableView->setToolTip(QStringLiteral("Список организаций"));
    ui->keyLogTableView->setToolTip(QStringLiteral("Список ключей выбранной организации"));
    ui->checkKeyButton->setToolTip(QStringLiteral("Проверить ключ из буфера обмена"));
    ui->copyKeyButton->setToolTip(QStringLiteral("Копировать ключ в буфер обмена"));
    ui->lineComment->setToolTip(QStringLiteral("Комментарий к выпуску"));

    connect(ui->lineOrg, &QLineEdit::textChanged, this, &MainWindow::GenerateKey);
    connect(ui->orgID, &QLineEdit::textChanged, this, &MainWindow::GenerateKey);
    connect(ui->lineHWID, &QLineEdit::textChanged, this, &MainWindow::GenerateKey);
    connect(ui->lineComment, &QLineEdit::textChanged, this, &MainWindow::updateActionAvailability);
    connect(ui->checkBox, &QCheckBox::clicked, this, &MainWindow::GenerateKey);
    connect(ui->dateEdit, &QDateEdit::dateChanged, this, &MainWindow::GenerateKey);
    connect(ui->pushButton, &QPushButton::clicked, this, &MainWindow::GenerateKey);
    connect(ui->addKeyToDbButton, &QPushButton::clicked, this, &MainWindow::DBAddKey);
    connect(ui->comboBox, qOverload<int>(&QComboBox::currentIndexChanged), this, &MainWindow::on_comboBox_currentIndexChanged);
    connect(ui->checkKeyButton, &QPushButton::clicked, this, &MainWindow::on_checkKeyButton_clicked);
    connect(ui->copyKeyButton, &QPushButton::clicked, this, &MainWindow::on_copyKeyButton_clicked);

    ui->comboBox->addItem(QStringLiteral("Нет профиля"));
    ui->comboBox->addItem(QStringLiteral("Ремонт"));
    ui->comboBox->addItem(QStringLiteral("Производство"));
    ui->comboBox->addItem(QStringLiteral("Градуировка"));

    connect(ui->checkBox, &QCheckBox::checkStateChanged, this, [this](Qt::CheckState state) {
        ui->dateEdit->setEnabled(state == Qt::Checked);
        GenerateKey();
    });
    ui->dateEdit->setDate(QDate::currentDate().addYears(1));

    config = KeyGenConfig::Load();
    applyConfig(true);

    setFixedSize(size());
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::setupFilters()
{
    organisationFilterEdit = new QLineEdit(ui->centralWidget);
    organisationFilterEdit->setPlaceholderText(QStringLiteral("Поиск по организациям"));
    organisationFilterEdit->setClearButtonEnabled(true);
    organisationFilterEdit->setGeometry(530, 10, 371, 24);
    ui->tableView->setGeometry(530, 38, 371, 123);

    keyFilterEdit = new QLineEdit(ui->centralWidget);
    keyFilterEdit->setPlaceholderText(QStringLiteral("Поиск по ключам"));
    keyFilterEdit->setClearButtonEnabled(true);
    keyFilterEdit->setGeometry(530, 170, 371, 24);
    ui->keyLogTableView->setGeometry(530, 198, 371, 153);

}

void MainWindow::TableOptionsIni()
{
    connect(ui->tableWidget, &QTableWidget::clicked, this, [this](const QModelIndex& index) {
        auto* item = ui->tableWidget->item(index.row(), 1);
        if (item == nullptr)
            return;
        item->setCheckState(item->checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked);
    });

    ui->tableWidget->setColumnCount(2);
    ui->tableWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableWidget->horizontalHeader()->hide();
    ui->tableWidget->horizontalHeader()->setStretchLastSection(true);
    ui->tableWidget->hideColumn(0);

    const QStringList items = {
        QStringLiteral("Заводской номер"),
        QStringLiteral("Пороги"),
        QStringLiteral("Время жизни"),
        QStringLiteral("Тип прибора"),
        QStringLiteral("Класс прибора"),
        QStringLiteral("Системные настройки"),
        QStringLiteral("Температурные пороги"),
        QStringLiteral("Температурная компенсация"),
        QStringLiteral("Градуировка")
    };

    for (int i = 0; i < items.length(); ++i) {
        ui->tableWidget->insertRow(i);
        auto* item = new QTableWidgetItem(items.at(i));
        item->setFlags(item->flags() & ~Qt::ItemIsEditable);
        item->setCheckState(Qt::Unchecked);
        ui->tableWidget->setItem(i, 1, item);
    }

    ui->tableWidget->resizeColumnsToContents();
    connect(ui->tableWidget, &QTableWidget::cellChanged, this, &MainWindow::changeTable);
    ui->tableWidget->setSelectionMode(QAbstractItemView::NoSelection);
}

void MainWindow::TableOrganisationsIni()
{
    organisationListController_.Setup(ui->tableView, organisationFilterEdit, this);
    organisationListController_.onSelectionChanged = [this](int row) {
        if (row < 0 || row >= static_cast<int>(db.GetOrganisations().size()))
            return;

        const auto& organisation = db.GetOrganisations().at(row);
        if (validateApiReady(QStringLiteral("загрузки ключей")))
            db.ReadKeys(organisation.ID);
        ui->orgID->setText(QString::number(organisation.ID));
        ui->lineOrg->setText(organisation.Name);
        ui->lineHWID->clear();
        ui->lineComment->clear();
        GenerateKey();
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
            db.AddOrganisation(name);
    };
    organisationListController_.onRefreshRequested = [this]() {
        if (!validateApiReady(QStringLiteral("обновления списка организаций")))
            return;
        db.ReadOrganisations();
    };
    organisationListController_.onDeleteRequested = [this](int row) {
        if (!validateApiReady(QStringLiteral("удаления организации")))
            return;
        if (row >= 0 && row < static_cast<int>(db.GetOrganisations().size()))
            db.DeleteOrganisation(db.GetOrganisations().at(row).ID);
    };
}

void MainWindow::TableKeysIni()
{
    keyListController_.Setup(ui->keyLogTableView, keyFilterEdit, this);
    keyListController_.onRowActivated = [this](int sourceRow) {
        fillFormFromKeyRow(sourceRow);
    };
    keyListController_.onRefreshRequested = [this]() {
        const int organisationRow = selectedOrganisationRow();
        if (organisationRow < 0 || organisationRow >= static_cast<int>(db.GetOrganisations().size()))
            return;
        if (!validateApiReady(QStringLiteral("обновления списка ключей")))
            return;
        db.ReadKeys(db.GetOrganisations().at(organisationRow).ID);
    };
    keyListController_.onExportRequested = [this]() {
        exportVisibleKeysToCsv();
    };
    keyListController_.onReissueRequested = [this](int sourceRow) {
        if (sourceRow < 0 || sourceRow >= static_cast<int>(db.GetKeys().size()))
            return;
        if (!validateApiReady(QStringLiteral("перевыпуска ключа")))
            return;

        bool ok = false;
        const QString comment = QInputDialog::getText(
            this,
            QStringLiteral("Перевыпуск ключа"),
            QStringLiteral("Комментарий к перевыпуску:"),
            QLineEdit::Normal,
            QStringLiteral("Перевыпуск ключа #%1").arg(db.GetKeys().at(sourceRow).KeyID),
            &ok);
        if (!ok)
            return;
        fillFormFromKeyRow(sourceRow);
        GenerateKey();
        db.ReissueKey(db.GetKeys().at(sourceRow).KeyID, comment);
    };
    keyListController_.onRestoreRequested = [this](int sourceRow) {
        if (sourceRow < 0 || sourceRow >= static_cast<int>(db.GetKeys().size()))
            return;
        if (!validateApiReady(QStringLiteral("восстановления ключа")))
            return;
        db.RestoreKey(db.GetKeys().at(sourceRow).KeyID);
    };
    keyListController_.onRevokeRequested = [this](int sourceRow) {
        if (sourceRow < 0 || sourceRow >= static_cast<int>(db.GetKeys().size()))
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
        db.RevokeKey(db.GetKeys().at(sourceRow).KeyID, reason);
    };
    keyListController_.onDeleteRequested = [this](int sourceRow) {
        if (sourceRow < 0 || sourceRow >= static_cast<int>(db.GetKeys().size()))
            return;
        if (!validateApiReady(QStringLiteral("удаления записи ключа")))
            return;
        db.DeleteKey(db.GetKeys().at(sourceRow).KeyID);
    };
}

void MainWindow::DBReadKeys()
{
    keyListController_.Populate(db.GetKeys());
    updateActionAvailability();
}

void MainWindow::DBReadOrganisations()
{
    clearKeyTable();
    organisationListController_.Populate(db.GetOrganisations());
    updateActionAvailability();
}

void MainWindow::DBAddKey()
{
    if (!validateApiReady(QStringLiteral("\u0434\u043e\u0431\u0430\u0432\u043b\u0435\u043d\u0438\u044f \u043a\u043b\u044e\u0447\u0430 \u0432 \u0431\u0430\u0437\u0443")))
        return;
    if (!validateGenerationReady())
        return;
    if (selectedOrganisationRow() < 0)
        return;

    db.AddKey(keyGenerationFormController_.BuildKeyInfo());
}


void MainWindow::changeTable()
{
    ui->comboBox->blockSignals(true);
    ui->comboBox->setCurrentIndex(0);
    ui->comboBox->blockSignals(false);
    GenerateKey();
}

void MainWindow::GenerateKey()
{
    const auto result = keyGenerationFormController_.Generate(config);
    if (!result.configValid) {
        keyGenShellController_.ShowError(ui->statusBar, result.error);
        keyGenerationFormController_.SetCopyEnabled(false);
        keyGenerationFormController_.SetAddToDbEnabled(false);
        keyGenerationFormController_.ClearGeneratedKey();
        keyGenerationFormController_.SetCheckEnabled(config.canCheckKeys());
        keyGenerationFormController_.SetGenerateEnabled(false);
        return;
    }

    keyGenerationFormController_.SetGenerateEnabled(true);

    if (!result.inputValid) {
        keyGenerationFormController_.SetCopyEnabled(false);
        keyGenerationFormController_.SetAddToDbEnabled(false);
        keyGenerationFormController_.ClearGeneratedKey();
        keyGenerationFormController_.SetCheckEnabled(config.canCheckKeys());
        updateActionAvailability();
        return;
    }

    if (result.generatedKey.isEmpty()) {
        keyGenShellController_.ShowError(ui->statusBar, result.error);
        keyGenerationFormController_.SetCopyEnabled(false);
        keyGenerationFormController_.SetAddToDbEnabled(false);
        keyGenerationFormController_.ClearGeneratedKey();
        keyGenerationFormController_.SetCheckEnabled(config.canCheckKeys());
        return;
    }

    keyGenerationFormController_.SetGeneratedKey(result.generatedKey);
    keyGenerationFormController_.SetCheckEnabled(config.canCheckKeys());
    keyGenerationFormController_.SetCopyEnabled(true);
    keyGenShellController_.ShowNotice(ui->statusBar, KeyGenShellController::Notice::KeyReady);
    updateActionAvailability();
}


void MainWindow::on_comboBox_currentIndexChanged(int index)
{
    if (index == 0)
        return;

    keyGenerationFormController_.ApplyProfileSelection(index);
    GenerateKey();
}


void MainWindow::on_checkKeyButton_clicked()
{
    const QString checkError = config.checkValidationError();
    if (!checkError.isEmpty()) {
        keyGenShellController_.ShowError(ui->statusBar, checkError);
        return;
    }

    const auto result = keyGenerationFormController_.CheckClipboardKey(QApplication::clipboard()->text(), config);
    if (!result.success || !result.details.has_value()) {
        keyGenShellController_.ShowError(ui->statusBar, result.error);
        return;
    }

    const auto& details = result.details.value();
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


void MainWindow::on_copyKeyButton_clicked()
{
    keyGenerationFormController_.CopyGeneratedKeyToClipboard();
    keyGenShellController_.ShowNotice(ui->statusBar, KeyGenShellController::Notice::KeyCopied);
}


void MainWindow::setupMenu()
{
    keyGenShellController_.SetupMenu({
        this,
        menuBar(),
        [this]() { openSettings(); },
        [this]() {
            if (!validateApiReady(QStringLiteral("обновления списка организаций")))
                return;
            db.ReadOrganisations();
        },
        [this]() { exportVisibleKeysToCsv(); }
    });
}

void MainWindow::openSettings()
{
    keyGenShellController_.OpenSettingsDialog({
        this,
        &config,
        ui->statusBar,
        [this](bool reloadData) { applyConfig(reloadData); }
    });
}

void MainWindow::applyConfig(bool reloadData)
{
    Q_UNUSED(reloadData)

    keyGenShellController_.ApplyConfig({
        &config,
        &db,
        ui->statusBar,
        [this]() { clearOrganisationState(); },
        [this]() { db.ReadOrganisations(); },
        [this]() { GenerateKey(); },
        [this]() { updateActionAvailability(); }
    });
}

void MainWindow::clearOrganisationState()
{
    keyGenShellController_.ClearOrganisationState({
        &organisationListController_,
        &keyListController_,
        ui->orgID,
        ui->lineOrg,
        ui->lineHWID,
        ui->lineComment,
        [this]() { updateActionAvailability(); }
    });
}

void MainWindow::clearKeyTable()
{
    keyGenShellController_.ClearKeyTable({
        &keyListController_,
        [this]() { updateActionAvailability(); }
    });
}

void MainWindow::exportVisibleKeysToCsv()
{
    keyGenShellController_.ExportVisibleKeysToCsv({
        this,
        ui->statusBar,
        &keyListController_,
        &db.GetKeys(),
        ui->lineOrg
    });
}

void MainWindow::fillFormFromKeyRow(int sourceRow)
{
    if (sourceRow < 0 || sourceRow >= static_cast<int>(db.GetKeys().size()))
        return;

    keyGenerationFormController_.FillFromKey(db.GetKeys().at(sourceRow));
    GenerateKey();
}


void MainWindow::updateActionAvailability()
{
    keyGenerationFormController_.SetCopyEnabled(keyGenerationFormController_.HasGeneratedKey());
    keyGenerationFormController_.SetCheckEnabled(config.canCheckKeys());
    keyGenerationFormController_.SetGenerateEnabled(config.canGenerateKeys());
    keyGenerationFormController_.SetAddToDbEnabled(
        db.isConfigured() &&
        selectedOrganisationRow() >= 0 &&
        keyGenerationFormController_.HasGeneratedKey());
}


bool MainWindow::validateApiReady(const QString& actionName) const
{
    return keyGenShellController_.ValidateApiReady(actionName, config, ui->statusBar);
}

bool MainWindow::validateGenerationReady() const
{
    return keyGenShellController_.ValidateGenerationReady(config, ui->statusBar);
}

int MainWindow::selectedOrganisationRow() const
{
    return organisationListController_.CurrentSourceRow();
}

} // namespace app::keygen

