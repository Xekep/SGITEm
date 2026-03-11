#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QHeaderView>
#include <QInputDialog>
#include <QItemSelection>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>

#include "keygensettingsdialog.h"

namespace app::keygen
{
MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , db(this)
{
    ui->setupUi(this);

    TableOrganisationsIni();
    TableKeysIni();
    TableOptionsIni();
    setupMenu();

    db.onReadOrgsFinish = [this]() { DBReadOrganisations(); };
    db.onReadKeysFinish = [this]() { DBReadKeys(); };
    db.onOrgSuccess = [this]() {
        clearKeyTable();
        if (db.isConfigured())
            db.ReadOrganisations();
    };
    db.onKeySuccess = [this]() {
        const int organisationRow = selectedOrganisationRow();
        if (organisationRow < 0 || organisationRow >= static_cast<int>(db.GetOrganisations().size())) {
            clearKeyTable();
            return;
        }
        db.ReadKeys(db.GetOrganisations().at(organisationRow).ID);
    };
    db.onErrorConnect = [this]() {
        clearKeyTable();
        ui->statusBar->showMessage(QStringLiteral("Ошибка: нет доступа к базе данных"), 10000);
    };
    db.onError = [this](const QString& reason) {
        clearKeyTable();
        ui->statusBar->showMessage(QStringLiteral("Ошибка: %1").arg(reason), 10000);
    };

    setFixedSize(geometry().width(), geometry().height());
    setWindowFlag(Qt::WindowMaximizeButtonHint, false);
    ui->lineOrg->setPlaceholderText(QStringLiteral("Название организации"));
    ui->lineHWID->setPlaceholderText(QStringLiteral("ID машины"));
    ui->plainTextEdit->setPlaceholderText(QStringLiteral("Поле для сгенерированного ключа"));
    ui->orgID->setPlaceholderText(QStringLiteral("ID организации"));
    ui->lineComment->setPlaceholderText(QStringLiteral("Комментарий"));

    const QRegularExpression re(QStringLiteral("^(0|[1-9][0-9]{0,3}|[1-5][0-9]{4}|6[0-4][0-9]{3}|65[0-4][0-9]{2}|655[0-2][0-9]|6553[0-5])$"));
    auto* validator = new QRegularExpressionValidator(re, this);
    ui->orgID->setValidator(validator);

    ui->lineOrg->setToolTip(QStringLiteral("Название организации"));
    ui->lineHWID->setToolTip(QStringLiteral("Идентификатор машины, для привязки ключа к рабочему месту"));
    ui->orgID->setToolTip(QStringLiteral("ID организации"));
    ui->plainTextEdit->setToolTip(QStringLiteral("Текст сгенерированного ключа"));
    ui->tableView->setToolTip(QStringLiteral("Список организаций"));
    ui->keyLogTableView->setToolTip(QStringLiteral("Список ключей выбранной организации"));
    ui->checkKeyButton->setToolTip(QStringLiteral("Проверить ключ в буфере обмена"));
    ui->copyKeyButton->setToolTip(QStringLiteral("Копировать ключ в буфер обмена"));
    ui->lineComment->setToolTip(QStringLiteral("Комментарий к ключу"));

    connect(ui->lineOrg, &QLineEdit::textChanged, this, &MainWindow::GenerateKey);
    connect(ui->orgID, &QLineEdit::textChanged, this, &MainWindow::GenerateKey);
    connect(ui->lineHWID, &QLineEdit::textChanged, this, &MainWindow::GenerateKey);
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
    });
    ui->dateEdit->setDate(QDate::currentDate().addYears(1));

    config = KeyGenConfig::Load();
    applyConfig(true);
}

MainWindow::~MainWindow()
{
    delete ui;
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
    auto* model = new QStandardItemModel(this);
    model->setColumnCount(2);
    model->setHorizontalHeaderLabels(QStringList() << QStringLiteral("ID") << QStringLiteral("Название организации"));
    ui->tableView->setModel(model);
    ui->tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableView->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tableView->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);

    QPalette palette = ui->tableView->palette();
    palette.setColor(QPalette::Inactive, QPalette::Highlight, palette.color(QPalette::Active, QPalette::Highlight));
    palette.setColor(QPalette::Inactive, QPalette::HighlightedText, Qt::white);
    ui->tableView->setPalette(palette);

    connect(ui->tableView->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            [this](const QItemSelection& selected, const QItemSelection&) {
        if (selected.isEmpty())
            return;

        const int row = selected.indexes().constFirst().row();
        if (row < 0 || row >= static_cast<int>(db.GetOrganisations().size()))
            return;

        const auto& organisation = db.GetOrganisations().at(row);
        db.ReadKeys(organisation.ID);
        ui->orgID->setText(QString::number(organisation.ID));
        ui->lineOrg->setText(organisation.Name);
        ui->lineHWID->clear();
        ui->lineComment->clear();
        GenerateKey();
    });

    ui->tableView->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->tableView, &QTableView::customContextMenuRequested, this, [this](const QPoint& pos) {
        const QModelIndex clickedIndex = ui->tableView->indexAt(pos);
        if (clickedIndex.isValid())
            ui->tableView->selectRow(clickedIndex.row());

        QMenu menu(this);
        QAction* addAction = menu.addAction(QStringLiteral("Добавить"));
        connect(addAction, &QAction::triggered, this, [this]() {
            bool ok = false;
            const QString name = QInputDialog::getText(this,
                                                       QStringLiteral("Добавить организацию"),
                                                       QStringLiteral("Название организации:"),
                                                       QLineEdit::Normal,
                                                       QStringLiteral("ООО Рога и Копыта"),
                                                       &ok).trimmed();
            if (ok && !name.isEmpty())
                db.AddOrganisation(name);
        });

        QAction* refreshAction = menu.addAction(QStringLiteral("Обновить список"));
        connect(refreshAction, &QAction::triggered, this, [this]() {
            ui->addKeyToDbButton->setEnabled(false);
            db.ReadOrganisations();
        });

        if (clickedIndex.isValid()) {
            QAction* deleteAction = menu.addAction(QStringLiteral("Удалить"));
            connect(deleteAction, &QAction::triggered, this, [this, row = clickedIndex.row()]() {
                if (row >= 0 && row < static_cast<int>(db.GetOrganisations().size()))
                    db.DeleteOrganisation(db.GetOrganisations().at(row).ID);
            });
        }

        menu.exec(ui->tableView->viewport()->mapToGlobal(pos));
    });
}

void MainWindow::TableKeysIni()
{
    auto* model = new QStandardItemModel(this);
    model->setColumnCount(4);
    model->setHorizontalHeaderLabels(QStringList()
                                     << QStringLiteral("HWID")
                                     << QStringLiteral("Истекает")
                                     << QStringLiteral("Время жизни")
                                     << QStringLiteral("Сгенерирован"));
    ui->keyLogTableView->setModel(model);
    ui->keyLogTableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->keyLogTableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->keyLogTableView->setSelectionMode(QAbstractItemView::SingleSelection);

    QPalette palette = ui->keyLogTableView->palette();
    palette.setColor(QPalette::Inactive, QPalette::Highlight, palette.color(QPalette::Active, QPalette::Highlight));
    palette.setColor(QPalette::Inactive, QPalette::HighlightedText, Qt::white);
    ui->keyLogTableView->setPalette(palette);

    auto fillFromKey = [this](const QModelIndex& index) {
        if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(db.GetKeys().size()))
            return;

        ui->tableWidget->blockSignals(true);
        ui->checkBox->blockSignals(true);
        ui->dateEdit->blockSignals(true);
        ui->lineHWID->blockSignals(true);

        const auto& selectedKey = db.GetKeys().at(index.row());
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
        GenerateKey();
    };

    connect(ui->keyLogTableView, &QTableView::clicked, this, fillFromKey);

    ui->keyLogTableView->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->keyLogTableView, &QTableView::customContextMenuRequested, this, [this, fillFromKey](const QPoint& pos) {
        const int organisationRow = selectedOrganisationRow();
        if (organisationRow < 0 || organisationRow >= static_cast<int>(db.GetOrganisations().size()))
            return;

        const QModelIndex clickedIndex = ui->keyLogTableView->indexAt(pos);
        if (clickedIndex.isValid())
            ui->keyLogTableView->selectRow(clickedIndex.row());

        QMenu menu(this);
        QAction* refreshAction = menu.addAction(QStringLiteral("Обновить список"));
        connect(refreshAction, &QAction::triggered, this, [this, organisationRow]() {
            db.ReadKeys(db.GetOrganisations().at(organisationRow).ID);
        });

        if (clickedIndex.isValid()) {
            fillFromKey(clickedIndex);
            QAction* deleteAction = menu.addAction(QStringLiteral("Удалить"));
            connect(deleteAction, &QAction::triggered, this, [this, row = clickedIndex.row()]() {
                if (row >= 0 && row < static_cast<int>(db.GetKeys().size()))
                    db.DeleteKey(db.GetKeys().at(row).KeyID);
            });
        }

        menu.exec(ui->keyLogTableView->viewport()->mapToGlobal(pos));
    });
}

void MainWindow::DBReadKeys()
{
    auto* model = qobject_cast<QStandardItemModel*>(ui->keyLogTableView->model());
    model->removeRows(0, model->rowCount());

    for (const auto& keyInfo : db.GetKeys()) {
        QList<QStandardItem*> items;
        items << new QStandardItem(keyInfo.HWID)
              << new QStandardItem(keyInfo.Expire ? keyInfo.ExpireDate : QStringLiteral("Никогда"))
              << new QStandardItem(keyInfo.LifeCounter ? QStringLiteral("Доступно") : QStringLiteral("Недоступно"))
              << new QStandardItem(QDateTime::fromString(keyInfo.CreateDate, QStringLiteral("yyyy-MM-dd hh:mm:ss")).toString(QStringLiteral("yyyy-MM-dd")));

        for (auto* item : items) {
            item->setFlags(item->flags() & ~Qt::ItemIsEditable);
            item->setTextAlignment(Qt::AlignCenter);
        }

        model->appendRow(items);
    }
}

void MainWindow::DBReadOrganisations()
{
    clearKeyTable();
    auto* model = qobject_cast<QStandardItemModel*>(ui->tableView->model());
    model->removeRows(0, model->rowCount());

    for (const auto& organisation : db.GetOrganisations()) {
        QList<QStandardItem*> items;
        auto* idItem = new QStandardItem(QString::number(organisation.ID));
        idItem->setFlags(idItem->flags() & ~Qt::ItemIsEditable);
        idItem->setTextAlignment(Qt::AlignCenter);
        items.append(idItem);

        auto* nameItem = new QStandardItem(organisation.Name);
        nameItem->setFlags(nameItem->flags() & ~Qt::ItemIsEditable);
        nameItem->setTextAlignment(Qt::AlignCenter);
        items.append(nameItem);

        model->appendRow(items);
    }
}

void MainWindow::DBAddKey()
{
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
    keyInfo.Comment = ui->lineComment->text();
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
    if (ui->lineOrg->text().isEmpty()) {
        ui->statusBar->showMessage(QStringLiteral("Ошибка: необходимо выбрать организацию"), 10000);
        ui->copyKeyButton->setEnabled(false);
        ui->addKeyToDbButton->setEnabled(false);
        ui->plainTextEdit->clear();
        ui->checkKeyButton->setEnabled(config.canCheckKeys());
        return;
    }
    if (ui->orgID->text().isEmpty()) {
        ui->statusBar->showMessage(QStringLiteral("Ошибка: необходимо выбрать ID организации"), 10000);
        ui->copyKeyButton->setEnabled(false);
        ui->addKeyToDbButton->setEnabled(false);
        ui->plainTextEdit->clear();
        ui->checkKeyButton->setEnabled(config.canCheckKeys());
        return;
    }
    if (!KeyGenerator::IsValidHwid(ui->lineHWID->text())) {
        ui->statusBar->showMessage(QStringLiteral("Ошибка: необходимо ввести корректный HWID"), 10000);
        ui->copyKeyButton->setEnabled(false);
        ui->addKeyToDbButton->setEnabled(false);
        ui->plainTextEdit->clear();
        ui->checkKeyButton->setEnabled(config.canCheckKeys());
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
    ui->addKeyToDbButton->setEnabled(db.isConfigured() && selectedOrganisationRow() >= 0);
    ui->statusBar->showMessage(QStringLiteral("Ключ сгенерирован"), 10000);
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
    QString keyString = QApplication::clipboard()->text();
    keyString.replace(QRegularExpression(QStringLiteral("[-]+ (.*) [-]+")), QString());
    keyString.remove(QLatin1Char('\n'));

    const QRegularExpression re(QStringLiteral("((?:[A-Za-z0-9+/]{4})*(?:[A-Za-z0-9+/]{2}==|[A-Za-z0-9+/]{3}=|[A-Za-z0-9+/]{4}))"));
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
    const QString originalText = ui->plainTextEdit->toPlainText();
    QString wrappedText;
    for (int i = 0; i < originalText.size(); i += 64)
        wrappedText.append(QStringLiteral("\n%1").arg(originalText.mid(i, 64)));

    const QString text = QStringLiteral("----- BEGIN KEY -----%1\n----- END KEY -----").arg(wrappedText);
    QApplication::clipboard()->setText(text);
    ui->statusBar->showMessage(QStringLiteral("Ключ скопирован в буфер обмена"), 10000);
}

void MainWindow::setupMenu()
{
    QMenu* settingsMenu = menuBar()->addMenu(QStringLiteral("Настройки"));
    QAction* settingsAction = settingsMenu->addAction(QStringLiteral("Параметры генератора..."));
    connect(settingsAction, &QAction::triggered, this, &MainWindow::openSettings);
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
        ui->statusBar->showMessage(QStringLiteral("Заполни настройки API и токен в меню 'Настройки'"), 10000);
    } else if (reloadData) {
        db.ReadOrganisations();
    }

    if (!ui->lineOrg->text().isEmpty() || !ui->orgID->text().isEmpty() || !ui->lineHWID->text().isEmpty()) {
        GenerateKey();
    } else {
        ui->checkKeyButton->setEnabled(config.canCheckKeys());
        ui->copyKeyButton->setEnabled(false);
        ui->addKeyToDbButton->setEnabled(false);
        ui->plainTextEdit->clear();
    }
}

void MainWindow::clearOrganisationState()
{
    if (ui->tableView->selectionModel() != nullptr)
        ui->tableView->selectionModel()->clear();
    ui->orgID->clear();
    ui->lineOrg->clear();
    ui->lineHWID->clear();
    ui->lineComment->clear();
    clearKeyTable();

    auto* model = qobject_cast<QStandardItemModel*>(ui->tableView->model());
    model->removeRows(0, model->rowCount());
}

void MainWindow::clearKeyTable()
{
    auto* model = qobject_cast<QStandardItemModel*>(ui->keyLogTableView->model());
    model->removeRows(0, model->rowCount());
}

int MainWindow::selectedOrganisationRow() const
{
    const auto* selectionModel = ui->tableView->selectionModel();
    if (selectionModel == nullptr || !selectionModel->currentIndex().isValid())
        return -1;
    return selectionModel->currentIndex().row();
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
