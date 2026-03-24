#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QFileDialog>
#include <QInputDialog>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>

#include "keycsvexporter.h"
#include "keygensettingsdialog.h"

namespace app::keygen
{
namespace
{
QString wrapKeyForClipboard(const QString& key)
{
    QString wrappedText;
    for (int i = 0; i < key.size(); i += 64)
        wrappedText.append(QStringLiteral("\n%1").arg(key.mid(i, 64)));
    return QStringLiteral("----- BEGIN KEY -----%1\n----- END KEY -----").arg(wrappedText);
}

QString safeFileStem(QString value)
{
    value.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]+")), QStringLiteral("_"));
    return value.trimmed();
}
}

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

    db.onReadOrgsFinish = [this]() { DBReadOrganisations(); };
    db.onReadKeysFinish = [this]() { DBReadKeys(); };
    db.onOrgSuccess = [this]() {
        ui->statusBar->showMessage(QStringLiteral("Операция с организациями выполнена"), 6000);
        if (db.isConfigured())
            db.ReadOrganisations();
    };
    db.onKeySuccess = [this]() {
        const int organisationRow = selectedOrganisationRow();
        ui->statusBar->showMessage(QStringLiteral("Операция с ключом выполнена"), 6000);
        if (organisationRow >= 0 && organisationRow < static_cast<int>(db.GetOrganisations().size())) {
            db.ReadKeys(db.GetOrganisations().at(organisationRow).ID);
        } else {
            clearKeyTable();
        }
    };
    db.onErrorConnect = [this]() {
        ui->statusBar->showMessage(QStringLiteral("Ошибка сети: нет ответа от API"), 10000);
        updateActionAvailability();
    };
    db.onError = [this](const QString& reason) {
        ui->statusBar->showMessage(QStringLiteral("Ошибка: %1").arg(reason), 10000);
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
    if (!validateApiReady(QStringLiteral("добавления ключа в базу")))
        return;
    if (!validateGenerationReady())
        return;
    if (selectedOrganisationRow() < 0)
        return;

    KeyInfo keyInfo;
    keyInfo.SN = ui->tableWidget->item(0, 1)->checkState() == Qt::Checked;
    keyInfo.Thresholds = ui->tableWidget->item(1, 1)->checkState() == Qt::Checked;
    keyInfo.LifeCounter = ui->tableWidget->item(2, 1)->checkState() == Qt::Checked;
    keyInfo.SensorType = ui->tableWidget->item(3, 1)->checkState() == Qt::Checked;
    keyInfo.DeviceClass = ui->tableWidget->item(4, 1)->checkState() == Qt::Checked;
    keyInfo.SysInfo = ui->tableWidget->item(5, 1)->checkState() == Qt::Checked;
    keyInfo.TempThresholds = ui->tableWidget->item(6, 1)->checkState() == Qt::Checked;
    keyInfo.TempCompensation = ui->tableWidget->item(7, 1)->checkState() == Qt::Checked;
    keyInfo.Calibration = ui->tableWidget->item(8, 1)->checkState() == Qt::Checked;
    keyInfo.OrgID = ui->orgID->text().toInt();
    keyInfo.HWID = ui->lineHWID->text().trimmed();
    keyInfo.Expire = ui->checkBox->isChecked();
    keyInfo.Comment = ui->lineComment->text().trimmed();
    keyInfo.ExpireDate = ui->checkBox->isChecked() ? ui->dateEdit->date().toString(QStringLiteral("dd-MM-yyyy")) : QString();

    db.AddKey(keyInfo);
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
    const QString generationConfigError = config.generationValidationError();
    if (!generationConfigError.isEmpty()) {
        ui->statusBar->showMessage(QStringLiteral("Ошибка: %1").arg(generationConfigError), 10000);
        ui->copyKeyButton->setEnabled(false);
        ui->addKeyToDbButton->setEnabled(false);
        ui->plainTextEdit->clear();
        ui->checkKeyButton->setEnabled(config.canCheckKeys());
        ui->pushButton->setEnabled(false);
        return;
    }

    ui->pushButton->setEnabled(true);

    if (ui->lineOrg->text().isEmpty() || ui->orgID->text().isEmpty() || !KeyGenerator::IsValidHwid(ui->lineHWID->text())) {
        ui->copyKeyButton->setEnabled(false);
        ui->addKeyToDbButton->setEnabled(false);
        ui->plainTextEdit->clear();
        ui->checkKeyButton->setEnabled(config.canCheckKeys());
        updateActionAvailability();
        return;
    }

    key.SetOptions(collectOptions());
    key.SetOrganisationName(ui->lineOrg->text());
    key.SetHWID(ui->lineHWID->text());
    key.SetOrganisationID(ui->orgID->text().toInt());
    key.SetExpireDate(ui->checkBox->isChecked() ? ui->dateEdit->date().toString(QStringLiteral("dd-MM-yyyy")) : QString());

    QString error;
    const QString generatedKey = key.BuildKey(config, &error);
    if (generatedKey.isEmpty()) {
        ui->statusBar->showMessage(QStringLiteral("Ошибка: %1").arg(error), 10000);
        ui->copyKeyButton->setEnabled(false);
        ui->addKeyToDbButton->setEnabled(false);
        ui->plainTextEdit->clear();
        ui->checkKeyButton->setEnabled(config.canCheckKeys());
        return;
    }

    ui->plainTextEdit->setPlainText(generatedKey);
    ui->checkKeyButton->setEnabled(config.canCheckKeys());
    ui->copyKeyButton->setEnabled(true);
    ui->statusBar->showMessage(QStringLiteral("Ключ готов"), 3000);
    updateActionAvailability();
}

void MainWindow::on_comboBox_currentIndexChanged(int index)
{
    if (index == 0)
        return;

    ui->tableWidget->blockSignals(true);
    for (int i = 0; i < ui->tableWidget->rowCount(); ++i) {
        const bool checked = index == 2 || (index == 1 && (i == 2 || i == 8)) || (index == 3 && i == 8);
        ui->tableWidget->item(i, 1)->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
    }
    ui->tableWidget->blockSignals(false);
    GenerateKey();
}

void MainWindow::on_checkKeyButton_clicked()
{
    const QString checkError = config.checkValidationError();
    if (!checkError.isEmpty()) {
        ui->statusBar->showMessage(QStringLiteral("Ошибка: %1").arg(checkError), 10000);
        return;
    }

    QString keyString = QApplication::clipboard()->text();
    keyString.replace(QRegularExpression(QStringLiteral("[-]+ (.*) [-]+")), QString());
    keyString.remove(QLatin1Char('\n'));

    const QRegularExpression re(
        QStringLiteral("((?:[A-Za-z0-9+/]{4})*(?:[A-Za-z0-9+/]{2}==|[A-Za-z0-9+/]{3}=|[A-Za-z0-9+/]{4}))"));
    const QRegularExpressionMatch match = re.match(keyString);
    if (!match.hasMatch()) {
        ui->statusBar->showMessage(QStringLiteral("Ключ в буфере обмена не найден"), 10000);
        return;
    }

    QString error;
    if (!key.ParseKey(match.captured(0), config, &error)) {
        ui->statusBar->showMessage(QStringLiteral("Ошибка: %1").arg(error), 10000);
        return;
    }

    QString message = QStringLiteral("Организация: %1\r\nID организации: %2\r\nID машины: %3")
                          .arg(key.GetOrganisationName())
                          .arg(key.GetOrganisationID())
                          .arg(key.GetHWID());
    if (!key.GetExpireDate().isEmpty())
        message.append(QStringLiteral("\r\nДата истечения: %1").arg(key.GetExpireDate()));

    QMessageBox::information(this, tr("Генератор"), message, QMessageBox::Ok);
}

void MainWindow::on_copyKeyButton_clicked()
{
    QApplication::clipboard()->setText(wrapKeyForClipboard(ui->plainTextEdit->toPlainText()));
    ui->statusBar->showMessage(QStringLiteral("Ключ скопирован в буфер обмена"), 6000);
}

void MainWindow::setupMenu()
{
    QMenu* settingsMenu = menuBar()->addMenu(QStringLiteral("Настройки"));
    QAction* settingsAction = settingsMenu->addAction(QStringLiteral("Параметры генератора..."));
    connect(settingsAction, &QAction::triggered, this, &MainWindow::openSettings);

    QMenu* actionsMenu = menuBar()->addMenu(QStringLiteral("Действия"));
    QAction* refreshAction = actionsMenu->addAction(QStringLiteral("Обновить организации"));
    connect(refreshAction, &QAction::triggered, this, [this]() {
        if (!validateApiReady(QStringLiteral("обновления списка организаций")))
            return;
        db.ReadOrganisations();
    });
    QAction* exportAction = actionsMenu->addAction(QStringLiteral("Экспорт текущего списка ключей в CSV"));
    connect(exportAction, &QAction::triggered, this, &MainWindow::exportVisibleKeysToCsv);

    QMenu* helpMenu = menuBar()->addMenu(QStringLiteral("Справка"));
    QAction* deployGuideAction = helpMenu->addAction(QStringLiteral("Развёртывание API"));
    connect(deployGuideAction, &QAction::triggered, this, [this]() {
        QMessageBox::information(
            this,
            QStringLiteral("Развёртывание API"),
            QStringLiteral(
                "1. Скопируй web/config.local.example.php в web/config.local.php.\n"
                "2. Выполни web/sgitemkeys.sql или migration_20260311.sql.\n"
                "3. Создай первый admin-токен через web/create_admin_token.php.\n"
                "4. Разверни API только по HTTPS.\n"
                "5. Настрой отдельные токены на чтение, выпуск и удаление."));
    });
}

void MainWindow::openSettings()
{
    KeyGenSettingsDialog dialog(config, this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    config = dialog.config();
    config.Save();
    applyConfig(true);
    ui->statusBar->showMessage(QStringLiteral("Настройки генератора сохранены"), 10000);
}

void MainWindow::applyConfig(bool reloadData)
{
    db.setConnectionSettings(config.requesterSettings());

    if (!config.canUseApi()) {
        clearOrganisationState();
        ui->statusBar->showMessage(QStringLiteral("API недоступен: %1").arg(config.apiValidationError()), 10000);
    } else if (reloadData) {
        db.ReadOrganisations();
    }

    GenerateKey();
    updateActionAvailability();
}

void MainWindow::clearOrganisationState()
{
    organisationListController_.ClearSelection();
    ui->orgID->clear();
    ui->lineOrg->clear();
    ui->lineHWID->clear();
    ui->lineComment->clear();
    clearKeyTable();
    organisationListController_.Clear();
    updateActionAvailability();
}

void MainWindow::clearKeyTable()
{
    keyListController_.Clear();
    updateActionAvailability();
}

void MainWindow::exportVisibleKeysToCsv()
{
    const QVector<int> sourceRows = keyListController_.VisibleSourceRows();
    if (sourceRows.isEmpty()) {
        ui->statusBar->showMessage(QStringLiteral("Нет данных для экспорта"), 6000);
        return;
    }

    const QString orgName = ui->lineOrg->text().trimmed().isEmpty()
        ? QStringLiteral("keys")
        : safeFileStem(ui->lineOrg->text().trimmed());
    const QString suggested =
        QStringLiteral("Ключи_%1_%2.csv")
            .arg(orgName)
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));

    const QString filePath = QFileDialog::getSaveFileName(
        this,
        QStringLiteral("Экспорт списка ключей"),
        suggested,
        QStringLiteral("CSV (*.csv)"));
    if (filePath.isEmpty())
        return;

    QString error;
    if (!KeyCsvExporter::Export(filePath, db.GetKeys(), sourceRows, &error)) {
        ui->statusBar->showMessage(error, 10000);
        return;
    }

    ui->statusBar->showMessage(QStringLiteral("CSV экспортирован"), 6000);
}

void MainWindow::fillFormFromKeyRow(int sourceRow)
{
    if (sourceRow < 0 || sourceRow >= static_cast<int>(db.GetKeys().size()))
        return;

    ui->tableWidget->blockSignals(true);
    ui->checkBox->blockSignals(true);
    ui->dateEdit->blockSignals(true);
    ui->lineHWID->blockSignals(true);
    ui->lineComment->blockSignals(true);

    const auto& selectedKey = db.GetKeys().at(sourceRow);
    ui->lineHWID->setText(selectedKey.HWID);
    ui->lineComment->setText(selectedKey.Comment);

    if (selectedKey.Expire) {
        ui->dateEdit->setDate(QDate::fromString(selectedKey.ExpireDate, QStringLiteral("yyyy-MM-dd")));
        ui->checkBox->setCheckState(Qt::Checked);
    } else {
        ui->checkBox->setCheckState(Qt::Unchecked);
    }

    ui->comboBox->setCurrentIndex(0);
    ui->tableWidget->item(0, 1)->setCheckState(selectedKey.SN ? Qt::Checked : Qt::Unchecked);
    ui->tableWidget->item(1, 1)->setCheckState(selectedKey.Thresholds ? Qt::Checked : Qt::Unchecked);
    ui->tableWidget->item(2, 1)->setCheckState(selectedKey.LifeCounter ? Qt::Checked : Qt::Unchecked);
    ui->tableWidget->item(3, 1)->setCheckState(selectedKey.SensorType ? Qt::Checked : Qt::Unchecked);
    ui->tableWidget->item(4, 1)->setCheckState(selectedKey.DeviceClass ? Qt::Checked : Qt::Unchecked);
    ui->tableWidget->item(5, 1)->setCheckState(selectedKey.SysInfo ? Qt::Checked : Qt::Unchecked);
    ui->tableWidget->item(6, 1)->setCheckState(selectedKey.TempThresholds ? Qt::Checked : Qt::Unchecked);
    ui->tableWidget->item(7, 1)->setCheckState(selectedKey.TempCompensation ? Qt::Checked : Qt::Unchecked);
    ui->tableWidget->item(8, 1)->setCheckState(selectedKey.Calibration ? Qt::Checked : Qt::Unchecked);

    ui->tableWidget->blockSignals(false);
    ui->checkBox->blockSignals(false);
    ui->dateEdit->blockSignals(false);
    ui->lineHWID->blockSignals(false);
    ui->lineComment->blockSignals(false);
    GenerateKey();
}

void MainWindow::updateActionAvailability()
{
    const bool canCopy = !ui->plainTextEdit->toPlainText().isEmpty();
    ui->copyKeyButton->setEnabled(canCopy);
    ui->checkKeyButton->setEnabled(config.canCheckKeys());
    ui->pushButton->setEnabled(config.canGenerateKeys());
    ui->addKeyToDbButton->setEnabled(
        db.isConfigured() &&
        selectedOrganisationRow() >= 0 &&
        !ui->plainTextEdit->toPlainText().isEmpty());
}

bool MainWindow::validateApiReady(const QString& actionName) const
{
    const QString error = config.apiValidationError();
    if (error.isEmpty())
        return true;

    ui->statusBar->showMessage(QStringLiteral("Невозможно выполнить %1: %2").arg(actionName, error), 10000);
    return false;
}

bool MainWindow::validateGenerationReady() const
{
    const QString error = config.generationValidationError();
    if (error.isEmpty())
        return true;

    ui->statusBar->showMessage(QStringLiteral("Невозможно сгенерировать ключ: %1").arg(error), 10000);
    return false;
}

int MainWindow::selectedOrganisationRow() const
{
    return organisationListController_.CurrentSourceRow();
}

QMap<KeyGenerator::Option, bool> MainWindow::collectOptions() const
{
    return {
        {KeyGenerator::SN, ui->tableWidget->item(0, 1)->checkState() == Qt::Checked},
        {KeyGenerator::Thresholds, ui->tableWidget->item(1, 1)->checkState() == Qt::Checked},
        {KeyGenerator::LifeCounter, ui->tableWidget->item(2, 1)->checkState() == Qt::Checked},
        {KeyGenerator::SensorType, ui->tableWidget->item(3, 1)->checkState() == Qt::Checked},
        {KeyGenerator::DeviceClass, ui->tableWidget->item(4, 1)->checkState() == Qt::Checked},
        {KeyGenerator::SysInfo, ui->tableWidget->item(5, 1)->checkState() == Qt::Checked},
        {KeyGenerator::TempThresholds, ui->tableWidget->item(6, 1)->checkState() == Qt::Checked},
        {KeyGenerator::TempCompensation, ui->tableWidget->item(7, 1)->checkState() == Qt::Checked},
        {KeyGenerator::Calibration, ui->tableWidget->item(8, 1)->checkState() == Qt::Checked}
    };
}
} // namespace app::keygen
