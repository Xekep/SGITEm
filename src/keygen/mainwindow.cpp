#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QRegularExpression>
#include <QRegularExpressionValidator>

namespace app::keygen
{
MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    TableOrganisationsIni();
    TableKeysIni();
    TableOptionsIni();

    connect(&db, &Database::ReadOrgsFinish, this, &MainWindow::DBReadOrganisations);
    connect(&db, &Database::ReadKeysFinish, this, &MainWindow::DBReadKeys);
    connect(&db, &Database::OrgSuccess, [this]()
    {
        auto model = ui->keyLogTableView->model();
        model->removeRows(0, model->rowCount());
        db.ReadOrganisations();
    });
    connect(&db, &Database::KeySuccess, [this]()
    {
        int orgid = ui->tableView->selectionModel()->currentIndex().row();
        orgid = db.GetOrganisations().at(orgid).ID;
        db.ReadKeys(orgid);
    });
    connect(&db, &Database::ErrorConnect, [this]()
    {
        auto model = ui->keyLogTableView->model();
        model->removeRows(0, model->rowCount());
        ui->tableView->selectionModel()->clear();
        ui->orgID->clear();
        ui->lineOrg->clear();
        ui->statusBar->showMessage("Ошибка: нет доступа к базе данных", 10000);
    });
    connect(&db, &Database::Error, [this](QString reason)
    {
        auto model = ui->keyLogTableView->model();
        model->removeRows(0, model->rowCount());
        ui->tableView->selectionModel()->clear();
        ui->orgID->clear();
        ui->lineOrg->clear();
        ui->statusBar->showMessage("Ошибка: " + reason, 10000);
    });

    db.ReadOrganisations();

    this->setFixedSize(this->geometry().width(),this->geometry().height());
    this->setWindowFlag(Qt::WindowMaximizeButtonHint, false);
    ui->lineOrg->setPlaceholderText(QString("Название организации"));
    ui->lineHWID->setPlaceholderText(QString("ID машины"));
    ui->plainTextEdit->setPlaceholderText(QString("Поле для сгенерированного ключа"));
    ui->orgID->setPlaceholderText(QString("ID организации"));
    ui->lineComment->setPlaceholderText(QString("Комментарий"));
    const QRegularExpression re("^(0|[1-9][0-9]{0,3}|[1-5][0-9]{4}|6[0-4][0-9]{3}|65[0-4][0-9]{2}|655[0-2][0-9]|6553[0-5])$");
    auto* validator = new QRegularExpressionValidator(re, this);
    ui->orgID->setValidator(validator);

    ui->lineOrg->setToolTip("Название организации");
    ui->lineHWID->setToolTip("Идентификатор машины, для привязки ключа к рабочему месту");
    ui->orgID->setToolTip("ID Организации (записывается при калибровке в датчик)");
    ui->plainTextEdit->setToolTip("Текст сгенерированного ключа");
    ui->tableView->setToolTip("Список организаций");
    ui->keyLogTableView->setToolTip("Список ключей выбранной организации");
    ui->checkKeyButton->setToolTip("Проверить ключ в буфере обмена");
    ui->copyKeyButton->setToolTip("Копировать ключ в буфер обмена");
    ui->lineComment->setToolTip("Комментарий к ключу");

    connect(ui->lineOrg, &QLineEdit::textChanged, this, &MainWindow::GenerateKey);
    connect(ui->orgID, &QLineEdit::textChanged, this, &MainWindow::GenerateKey);
    connect(ui->lineHWID, &QLineEdit::textChanged, this, &MainWindow::GenerateKey);
    connect(ui->checkBox, &QCheckBox::clicked, this, &MainWindow::GenerateKey);
    connect(ui->dateEdit, &QDateEdit::dateChanged, this, &MainWindow::GenerateKey);
    connect(ui->pushButton, &QPushButton::clicked, this, &MainWindow::GenerateKey);
    connect(ui->addKeyToDbButton, &QPushButton::clicked, this, &MainWindow::DBAddKey);

    ui->comboBox->addItem("Нет профиля");
    ui->comboBox->addItem("Ремонт");
    ui->comboBox->addItem("Производство");
    ui->comboBox->addItem("Градуировка");

    connect(ui->checkBox, &QCheckBox::checkStateChanged, this, [this](Qt::CheckState state) { ui->dateEdit->setEnabled(state == Qt::Checked); });
    ui->dateEdit->setDate(QDate::currentDate().addYears(1));
}

void MainWindow::TableOptionsIni()
{
    connect(ui->tableWidget, &QTableWidget::clicked, [this](const QModelIndex& index)
    {
        auto item = ui->tableWidget->item(index.row(), 1);
        if(item->checkState() == Qt::Checked)
            item->setCheckState(Qt::Unchecked);
        else
            item->setCheckState(Qt::Checked);
    });
    ui->tableWidget->setColumnCount(2);
    ui->tableWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableWidget->horizontalHeader()->hide();
    ui->tableWidget->horizontalHeader()->setStretchLastSection(true);
    ui->tableWidget->hideColumn(0);
    QStringList items = {"Заводской номер",
                         "Пороги",
                         "Время жизни",
                         "Тип прибора",
                         "Класс прибора",
                         "Системные настройки",
                         "Температурные пороги",
                         "Температурная компенсация",
                         "Градуировка" };
    for(int i = 0; i<items.length(); i++){
        ui->tableWidget->insertRow(i);
        QTableWidgetItem *item = new QTableWidgetItem(items.at(i));
        item->setFlags(item->flags() & ~Qt::ItemIsEditable);
        item->setCheckState(Qt::Unchecked);
        ui->tableWidget->setItem(i,1, item);
    }
    ui->tableWidget->resizeColumnsToContents();
    connect(ui->tableWidget, &QTableWidget::cellChanged, this, &MainWindow::changeTable);
    ui->tableWidget->setSelectionMode(QAbstractItemView::NoSelection);
}

void MainWindow::TableOrganisationsIni()
{
    QStandardItemModel* csvModel = new QStandardItemModel(this);
    csvModel->setColumnCount(1);
    csvModel->setHorizontalHeaderLabels(QStringList() << "ID" << "Название организации");
    ui->tableView->setModel(csvModel);
    ui->tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableView->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tableView->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);

    QPalette p = ui->tableView->palette();
    p.setColor(QPalette::Inactive, QPalette::Highlight, p.color(QPalette::Active, QPalette::Highlight));
    p.setColor(QPalette::Inactive, QPalette::HighlightedText, Qt::white);
    ui->tableView->setPalette(p);

    auto handlerSelection = [this](const QItemSelection & selected,
            const QItemSelection & deselected)
    {
        if(selected.isEmpty()) return;
        if(!ui->plainTextEdit->document()->isEmpty())
            ui->addKeyToDbButton->setEnabled(true);
        auto index = selected.indexes().at(0).row();
        int orgid = db.GetOrganisations().at(index).ID;
        QString name = db.GetOrganisations().at(index).Name;
        db.ReadKeys(orgid);
        ui->orgID->setText(QString::number(orgid));
        ui->lineOrg->setText(name);
        ui->lineHWID->clear();
    };

    connect(
     ui->tableView->selectionModel(),
     &QItemSelectionModel::selectionChanged,
     this,
     handlerSelection
    );

    ui->tableView->setContextMenuPolicy(Qt::CustomContextMenu);
    auto menuHandler = [this](QPoint pos)
    {
        bool valid = ui->tableView->selectionModel()->currentIndex().isValid();


        QMenu * menu = new QMenu(this);
        QAction * add = new QAction("Добавить", this);

        connect(add, &QAction::triggered, this, [this]()
        {
            bool ok;
            QString name = QInputDialog::getText( this,
                                                 "Добавить организацию",
                                                 "Название организации:",
                                                 QLineEdit::Normal,
                                                 "ООО Рога И Копыта",
                                                 &ok
                                                );
            if(ok)
            {
                db.AddOrganisation(name);
            }
        });
        menu->addAction(add);

        QAction * ref = new QAction("Обновить список", this);
        connect(ref, &QAction::triggered, this, [this](){
            ui->addKeyToDbButton->setEnabled(false);
            db.ReadOrganisations();
        });
        menu->addAction(ref);

        if(valid)
        {
            QAction * del = new QAction("Удалить", this);
            connect(del, &QAction::triggered, this, [this]()
            {
                ui->addKeyToDbButton->setEnabled(false);
                int index = ui->tableView->selectionModel()->currentIndex().row();
                int orgid = db.GetOrganisations().at(index).ID;
                db.DeleteOrganisation(orgid);
            });
            menu->addAction(del);
        }

        menu->popup(ui->tableView->viewport()->mapToGlobal(pos));
    };
    connect(ui->tableView, &QTableView::customContextMenuRequested, this, menuHandler);
}

void MainWindow::TableKeysIni()
{
    QStandardItemModel* csvModel = new QStandardItemModel(this);
    csvModel->setColumnCount(1);
    csvModel->setHorizontalHeaderLabels(
                QStringList()
                << "HWID"
                << "Истекает"
                << "Время жизни"
                << "Сгенерирован"
                );
    ui->keyLogTableView->setModel(csvModel);
    ui->keyLogTableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->keyLogTableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->keyLogTableView->setSelectionMode(QAbstractItemView::SingleSelection);

    QPalette p = ui->keyLogTableView->palette();
    p.setColor(QPalette::Inactive, QPalette::Highlight, p.color(QPalette::Active, QPalette::Highlight));
    p.setColor(QPalette::Inactive, QPalette::HighlightedText, Qt::white);
    ui->keyLogTableView->setPalette(p);

    auto handlerClicked = [this](const QModelIndex & index)
    {
        ui->tableWidget->blockSignals(true);
        ui->checkBox->blockSignals(true);
        ui->dateEdit->blockSignals(true);
        ui->lineHWID->blockSignals(true);

        int i = index.row();
        auto key = db.GetKeys().at(i);
        ui->lineHWID->setText(key.HWID);
        ui->lineComment->setText(key.Comment);

        if(key.Expire)
        {
            QDate date = QDate::fromString(key.ExpireDate, "yyyy-MM-dd");
            ui->dateEdit->setDate(date);
            ui->checkBox->setCheckState(Qt::Checked);
        }
        else
        {
            ui->checkBox->setCheckState(Qt::Unchecked);
        }
        ui->comboBox->setCurrentIndex(0);
        ui->tableWidget->item(0, 1)->setCheckState( key.SN ? Qt::Checked : Qt::Unchecked);
        ui->tableWidget->item(1, 1)->setCheckState( key.Thresholds ? Qt::Checked : Qt::Unchecked);
        ui->tableWidget->item(2, 1)->setCheckState( key.LifeCounter ? Qt::Checked : Qt::Unchecked);
        ui->tableWidget->item(3, 1)->setCheckState( key.SensorType ? Qt::Checked : Qt::Unchecked);
        ui->tableWidget->item(4, 1)->setCheckState( key.DeviceClass ? Qt::Checked : Qt::Unchecked);
        ui->tableWidget->item(5, 1)->setCheckState( key.SysInfo ? Qt::Checked : Qt::Unchecked);
        ui->tableWidget->item(6, 1)->setCheckState( key.TempThresholds ? Qt::Checked : Qt::Unchecked);
        ui->tableWidget->item(7, 1)->setCheckState( key.TempCompensation ? Qt::Checked : Qt::Unchecked);
        ui->tableWidget->item(8, 1)->setCheckState( key.Calibration ? Qt::Checked : Qt::Unchecked);
        ui->tableWidget->blockSignals(false);
        ui->checkBox->blockSignals(false);
        ui->dateEdit->blockSignals(false);
        ui->lineHWID->blockSignals(false);
        GenerateKey();
    };

    connect(
     ui->keyLogTableView,
     &QTableView::clicked,
     this,
     handlerClicked
    );

    ui->keyLogTableView->setContextMenuPolicy(Qt::CustomContextMenu);
    auto menuHandler = [this, handlerClicked](QPoint pos)
    {       
        auto table1CurrentIndex = ui->tableView->selectionModel()->currentIndex();
        bool tableOrgsValid = table1CurrentIndex.isValid();
        if(!tableOrgsValid) return;

        QMenu * menu = new QMenu(this);

        QAction * ref = new QAction("Обновить список", this);
        connect(ref, &QAction::triggered, this, [this,table1CurrentIndex](){
            int index = table1CurrentIndex.row();
            int orgid = db.GetOrganisations().at(index).ID;
            db.ReadKeys(orgid);
        });
        menu->addAction(ref);

        auto table2selectionModel = ui->keyLogTableView->selectionModel();
        auto table2CurrentIndex = table2selectionModel->currentIndex();

        bool tableKeysValid = table2CurrentIndex.isValid();

        if(tableKeysValid && table2selectionModel->hasSelection())
        {
            handlerClicked(table2CurrentIndex);

            QAction * del = new QAction("Удалить", this);
            connect(del, &QAction::triggered, this, [this, table2CurrentIndex]()
            {
                int index = table2CurrentIndex.row();
                int keyid = db.GetKeys().at(index).KeyID;
                db.DeleteKey(keyid);
            });
            menu->addAction(del);
        }

        menu->popup(ui->keyLogTableView->viewport()->mapToGlobal(pos));
    };
    connect(ui->keyLogTableView, &QTableView::customContextMenuRequested, this, menuHandler);
}

void MainWindow::DBReadKeys()
{
    auto keys = db.GetKeys();
    auto model = (QStandardItemModel*)ui->keyLogTableView->model();
    model->removeRows(0, model->rowCount());
    for (auto key : keys)
    {
        QStandardItem* item = new QStandardItem(key.HWID);
        item->setFlags(item->flags() & ~Qt::ItemIsEditable);

        QList<QStandardItem*> list(
        {
                        new QStandardItem(key.HWID),
                        new QStandardItem(key.Expire ? key.ExpireDate : "Никогда"),
                        new QStandardItem(key.LifeCounter ? "Доступно" : "Недоступно"),
                        new QStandardItem(QDateTime::fromString(key.CreateDate, "yyyy-MM-dd hh:mm:ss").toString("yyyy-MM-dd"))
        });

        for(auto item : list)
        {
            item->setFlags(item->flags() & ~Qt::ItemIsEditable);
            item->setTextAlignment(Qt::AlignCenter);
        }

        model->appendRow(list);
    }
}
void MainWindow::DBReadOrganisations()
{
    auto orgs = db.GetOrganisations();
    auto model = (QStandardItemModel*)ui->keyLogTableView->model();
    model->removeRows(0, model->rowCount());
    model = (QStandardItemModel*)ui->tableView->model();
    model->removeRows(0, model->rowCount());
    for (auto org : orgs)
    {
        QList<QStandardItem*> items;
        QStandardItem* item = new QStandardItem(QString::number(org.ID));
        item->setFlags(item->flags() & ~Qt::ItemIsEditable);
        item->setTextAlignment(Qt::AlignCenter);
        items.append(item);
        item = new QStandardItem(org.Name);
        item->setFlags(item->flags() & ~Qt::ItemIsEditable);
        item->setTextAlignment(Qt::AlignCenter);
        items.append(item);

        model->appendRow(items);
    }
}

void MainWindow::DBAddKey()
{
    if (ui->tableView->selectionModel()->selectedRows().count() < 1)
        return;
    KeyInfo key;

    key.SN = ui->tableWidget->item(0, 1)->checkState();
    key.Thresholds = ui->tableWidget->item(1, 1)->checkState();
    key.LifeCounter = ui->tableWidget->item(2, 1)->checkState();
    key.SensorType = ui->tableWidget->item(3, 1)->checkState();
    key.DeviceClass = ui->tableWidget->item(4, 1)->checkState();
    key.SysInfo = ui->tableWidget->item(5, 1)->checkState();
    key.TempThresholds = ui->tableWidget->item(6, 1)->checkState();
    key.TempCompensation = ui->tableWidget->item(7, 1)->checkState();
    key.Calibration = ui->tableWidget->item(8, 1)->checkState();

    key.OrgID = ui->orgID->text().toUInt();
    key.HWID = ui->lineHWID->text();
    key.Expire = ui->checkBox->isChecked();

    key.Comment = ui->lineComment->text();

    if(ui->checkBox->isChecked())
        key.ExpireDate = ui->dateEdit->date().toString("dd-MM-yyyy");
    else
        key.ExpireDate = "";

    db.AddKey(key);
}

MainWindow::~MainWindow()
{
    delete ui;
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
    if(ui->lineOrg->text().isEmpty())
    {
        ui->statusBar->showMessage("Ошибка: необходимо ввести название организации", 10000);
        ui->checkKeyButton->setEnabled(false);
        ui->copyKeyButton->setEnabled(false);
        ui->addKeyToDbButton->setEnabled(false);
        ui->plainTextEdit->clear();
        return;
    }
    if(ui->orgID->text().isEmpty())
    {
        ui->statusBar->showMessage("Ошибка: необходимо ввести ID организации", 10000);
        ui->checkKeyButton->setEnabled(false);
        ui->copyKeyButton->setEnabled(false);
        ui->addKeyToDbButton->setEnabled(false);
        ui->plainTextEdit->clear();
        return;
    }
    if (!QRegularExpression("^[0-9a-f]{40}$").match(ui->lineHWID->text()).hasMatch())
    {
        ui->statusBar->showMessage("Ошибка: необходимо ввести корректный HWID", 10000);
        ui->checkKeyButton->setEnabled(false);
        ui->copyKeyButton->setEnabled(false);
        ui->addKeyToDbButton->setEnabled(false);
        ui->plainTextEdit->clear();
        return;
    }
    std::map<int, bool> options;
    options.insert({keygen::SN, ui->tableWidget->item(0, 1)->checkState()});
    options.insert({keygen::Thresholds, ui->tableWidget->item(1, 1)->checkState()});
    options.insert({keygen::LifeCounter, ui->tableWidget->item(2, 1)->checkState()});
    options.insert({keygen::SensorType, ui->tableWidget->item(3, 1)->checkState()});
    options.insert({keygen::DeviceClass, ui->tableWidget->item(4, 1)->checkState()});
    options.insert({keygen::SysInfo, ui->tableWidget->item(5, 1)->checkState()});
    options.insert({keygen::TempThresholds, ui->tableWidget->item(6, 1)->checkState()});
    options.insert({keygen::TempCompensation, ui->tableWidget->item(7, 1)->checkState()});
    options.insert({keygen::Calibration, ui->tableWidget->item(8, 1)->checkState()});
    key.SetOptions(options);
    key.SetOrganisationName(ui->lineOrg->text());
    key.SetHWID(ui->lineHWID->text());
    key.SetOrganisationID(ui->orgID->text().toInt());
    if(ui->checkBox->isChecked())
        key.SetExpireDate(ui->dateEdit->date().toString("dd-MM-yyyy"));
    else
    {
        key.SetExpireDate(QString());
    }
    ui->plainTextEdit->setPlainText(key.GetKey());
    ui->checkKeyButton->setEnabled(true);
    ui->copyKeyButton->setEnabled(true);
    if (ui->tableView->selectionModel()->selectedRows().count() > 0)
        ui->addKeyToDbButton->setEnabled(true);
    ui->statusBar->showMessage("Ключ сгенерирован", 10000);
}

void MainWindow::on_comboBox_currentIndexChanged(int index)
{
    if(index == 0) return;
    ui->tableWidget->blockSignals(true);
    int count = ui->tableWidget->rowCount();
    for(int i = 0; i<count; i++)
    {
        ui->tableWidget->item(i, 1)->setCheckState((index == 2 || (index == 1 && (i == 2 || i == 8)) || (index == 3 && i == 8)) ? Qt::Checked : Qt::Unchecked);
    }
    ui->tableWidget->blockSignals(false);

    GenerateKey();
}



void MainWindow::on_checkKeyButton_clicked()
{
    QString keyString = QApplication::clipboard()->text();

    keyString.replace(QRegularExpression("[-]+ (.*) [-]+"), "");
    keyString = keyString.remove("\n");
    QRegularExpression re("((?:[A-Za-z0-9+/]{4})*(?:[A-Za-z0-9+/]{2}==|[A-Za-z0-9+/]{3}=|[A-Za-z0-9+/]{4}))");
    QRegularExpressionMatch match = re.match(keyString);

    if(!match.hasMatch() || (keyString = match.captured(0)).isEmpty() || !key.ParseKey(keyString))
    {
        ui->statusBar->showMessage("Ключ в буфере обмена не найден", 10000);
        return;
    }

    QString message = "Организация: " + key.GetOrganisationName() +
                      "\r\nID организации: " + QString::number(key.GetOrganisationID()) +
                      "\r\nID машины: " + key.GetHWID();
    QString date = key.GetExpireDate();
    if(!date.isEmpty())
         message.append("\r\nДата истечения: " + date);

    QMessageBox::information(this, tr("Генератор"), message, QMessageBox::Ok);

}

void MainWindow::on_copyKeyButton_clicked()
{
    QString origText = ui->plainTextEdit->toPlainText();
    QString text;
    for (int i = 0; i < origText.size(); i += 64)
    {
        text.append(QString("\n%1").arg(origText.mid(i,64)));
    }
    text = QString("----- BEGIN KEY -----%1\n----- END KEY -----").arg(text);
    QApplication::clipboard()->setText(text);
    ui->statusBar->showMessage("Ключ скопирован в буфер обмена", 10000);
}

} // namespace app::keygen





