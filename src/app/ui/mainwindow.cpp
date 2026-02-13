#include "app/ui/mainwindow.h"
#include "ui_mainwindow.h"
#include "build_version.h"
#include <QMouseEvent>
#include <algorithm>
#include <QSignalBlocker>

namespace app::ui
{
app::core::Settings* mySettings;
app::core::Activate& activate = app::core::Activate::Instance();
int currentGasMix = GasMixTable::GasMix1;

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    deviceBackend = std::make_unique<device::DeviceBackend>();
    for (int i = 0; i < 7; i++)
        sgitemArr.push_back(std::make_unique<device::ThreadedDeviceSession>(*deviceBackend, i));

    timer1 = new QTimer(this);
    timer2 = new QTimer(this);
    timer3 = new QTimer(this);
    timer4 = new QTimer(this);

    timer1->start(850);
    timer2->start(850);
    timer3->start(850);
    timer4->start(850);

    ui->mainTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->thresoldTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->tempthresoldTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->workModeTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->workModeTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->calibrationTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->calibrationTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->systemInfoTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->systemInfoTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->tempcompTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->coeffcompTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->methaneTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->methaneTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->carbonMonoxideTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->carbonMonoxideTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);

    const std::array<QTableWidget*, 9> tables = {
        ui->mainTableWidget,
        ui->thresoldTableWidget,
        ui->tempthresoldTableWidget,
        ui->workModeTableWidget,
        ui->calibrationTableWidget,
        ui->systemInfoTableWidget,
        ui->tempcompTableWidget,
        ui->methaneTableWidget,
        ui->carbonMonoxideTableWidget
    };
    for (auto* table : tables)
    {
        table->setAlternatingRowColors(true);
        table->verticalHeader()->setDefaultSectionSize(24);
        table->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
    }
    {
        QFont f = ui->workModeTableWidget->font();
        f.setPointSize(f.pointSize() + 1);
        ui->workModeTableWidget->setFont(f);
        ui->calibrationTableWidget->setFont(f);
    }
    ui->systemInfoTableWidget->verticalHeader()->setDefaultSectionSize(20);
    ui->systemInfoTableWidget->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    auto alignColumnRight = [](QTableWidget* table, int column) {
        for (int row = 0; row < table->rowCount(); ++row)
        {
            auto* item = table->item(row, column);
            if (item != nullptr)
                item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        }
    };
    alignColumnRight(ui->workModeTableWidget, 1);
    alignColumnRight(ui->workModeTableWidget, 2);
    alignColumnRight(ui->workModeTableWidget, 3);
    alignColumnRight(ui->workModeTableWidget, 4);
    alignColumnRight(ui->calibrationTableWidget, 1);
    alignColumnRight(ui->calibrationTableWidget, 2);
    alignColumnRight(ui->calibrationTableWidget, 3);
    ui->workModeTableWidget->setStyleSheet(
        "QTableWidget::item:selected { background: #cfe8ff; color: #111111; }");
    ui->calibrationTableWidget->setStyleSheet(
        "QTableWidget::item:selected { background: #cfe8ff; color: #111111; }");

    ui->coeffcompTableWidget->horizontalHeaderItem(1)->setToolTip("Коэфф. компенсации при температуре ≥ Темп. 1");
    ui->coeffcompTableWidget->item(0, 1)->setToolTip("Коэфф. компенсации при температуре ≥ Темп. 1");
    ui->coeffcompTableWidget->horizontalHeaderItem(2)->setToolTip("Коэфф. компенсации при температуре ≥ Темп. 2");
    ui->coeffcompTableWidget->item(0, 2)->setToolTip("Коэфф. компенсации при температуре ≥ Темп. 2");
    ui->coeffcompTableWidget->horizontalHeaderItem(3)->setToolTip("Коэфф. компенсации при температуре ≥ Темп. 3");
    ui->coeffcompTableWidget->item(0, 3)->setToolTip("Коэфф. компенсации при температуре ≥ Темп. 3");
    ui->coeffcompTableWidget->horizontalHeaderItem(0)->setToolTip("Коэфф. компенсации при температуре < Темп. 1");
    ui->coeffcompTableWidget->item(0, 0)->setToolTip("Коэфф. компенсации при температуре < Темп. 1");

    ui->coeffcompTableWidget->horizontalHeaderItem(1)->setBackground(::ui::theme::kTempCompC1);
    ui->coeffcompTableWidget->horizontalHeaderItem(2)->setBackground(::ui::theme::kTempCompC2);
    ui->coeffcompTableWidget->horizontalHeaderItem(3)->setBackground(::ui::theme::kTempCompC3);
    ui->coeffcompTableWidget->horizontalHeaderItem(0)->setBackground(::ui::theme::kTempCompC4);

    ui->tempcompTableWidget->horizontalHeaderItem(0)->setBackground(::ui::theme::kTempCompC1);
    ui->tempcompTableWidget->horizontalHeaderItem(1)->setBackground(::ui::theme::kTempCompC2);
    ui->tempcompTableWidget->horizontalHeaderItem(2)->setBackground(::ui::theme::kTempCompC3);


    connect(timer1, SIGNAL(timeout()), SLOT(timerOverflow1()));
    connect(timer2, SIGNAL(timeout()), SLOT(timerOverflow2()));
    connect(timer3, SIGNAL(timeout()), SLOT(timerOverflow3()));
    connect(timer4, SIGNAL(timeout()), SLOT(timerOverflow4()));

    connect(ui->actionAbout, SIGNAL(triggered()), SLOT(aboutButton()));
    connect(ui->actionResetDevices, SIGNAL(triggered()), SLOT(resetAllDevicesButton()));
    connect(ui->actionSettings, SIGNAL(triggered()), SLOT(settingsButton()));
    connect(ui->actionStart, SIGNAL(triggered()), SLOT(startButton()));
    connect(ui->actionLicenseKey, SIGNAL(triggered()), SLOT(licenseButton()));
    connect(ui->carbonMonoxideTableWidget, SIGNAL(itemChanged(QTableWidgetItem*)), SLOT(verifyCalibrationTab()));
    connect(ui->methaneTableWidget, SIGNAL(itemChanged(QTableWidgetItem*)), SLOT(verifyCalibrationTab()));
    connect(ui->tempcompTableWidget, SIGNAL(itemChanged(QTableWidgetItem*)), SLOT(verifyTempCompTab()));
    connect(ui->coeffcompTableWidget, SIGNAL(itemChanged(QTableWidgetItem*)), SLOT(verifyTempCompTab()));
    connect(ui->defaultLifeButton, SIGNAL(clicked()), SLOT(defaultButton()));
    connect(ui->carbonMonoxideRadioButton, SIGNAL(clicked()), SLOT(typeGasDetector()));
    connect(ui->methaneRadioButton, SIGNAL(clicked()), SLOT(typeGasDetector()));
    connect(ui->setGasMix1RadioButton, SIGNAL(clicked()), SLOT(gasMixRadionButtons()));
    connect(ui->setGasMix2RadioButton, SIGNAL(clicked()), SLOT(gasMixRadionButtons()));
    connect(ui->setGasMix3RadioButton, SIGNAL(clicked()), SLOT(gasMixRadionButtons()));
    connect(ui->thresoldTableWidget, SIGNAL(itemChanged(QTableWidgetItem*)), SLOT(setttingsTabChanged()));
    connect(ui->mainTableWidget, SIGNAL(itemChanged(QTableWidgetItem*)), SLOT(setttingsTabChanged()));
    connect(ui->tempthresoldTableWidget, SIGNAL(itemChanged(QTableWidgetItem*)), SLOT(setttingsTabChanged()));
    connect(ui->readSettingsButton, SIGNAL(clicked()), SLOT(readSettingsButton()));
    connect(ui->readTCompSettingsButton, SIGNAL(clicked()), SLOT(readTCompSettingsButton()));
    connect(ui->writeSettingsButton, SIGNAL(clicked()), SLOT(writeButton()));
    connect(ui->writeTCompSettingsButton, SIGNAL(clicked()), SLOT(writeButton()));
    connect(ui->plusButton, SIGNAL(clicked()), SLOT(plusButton()));
    connect(ui->minusButton, SIGNAL(clicked()), SLOT(minusButton()));
    connect(ui->addrSpinBox1, SIGNAL(valueChanged(int)), SLOT(addrSpinChanged2(int)));
    connect(ui->addrSpinBox2, SIGNAL(valueChanged(int)), SLOT(addrSpinChanged(int)));
    connect(ui->addrSpinBox3, SIGNAL(valueChanged(int)), SLOT(addrSpinChanged(int)));
    connect(ui->addrSpinBox4, SIGNAL(valueChanged(int)), SLOT(addrSpinChanged2(int)));
    connect(ui->addrSpinBox5, SIGNAL(valueChanged(int)), SLOT(addrSpinChanged2(int)));
    connect(ui->tabWidget, SIGNAL(currentChanged(int)), SLOT(tabChanged(int)));
    connect(ui->industrialRadioButton, SIGNAL(clicked()), SLOT(setttingsTabChanged()));
    connect(ui->domesticRadioButton, SIGNAL(clicked()), SLOT(setttingsTabChanged()));
    connect(ui->valveRadioButton, SIGNAL(clicked()), SLOT(setttingsTabChanged()));
    connect(ui->noValveRadioButton, SIGNAL(clicked()), SLOT(setttingsTabChanged()));
    connect(ui->tempCorrButton, SIGNAL(clicked()), SLOT(tempCorrButton()));
    connect(ui->openJournalButton, SIGNAL(clicked()), SLOT(openJournalButton()));

    connect(ui->GMALL1,  SIGNAL(clicked()), SLOT(calibrateAll()));
    connect(ui->GMALL2,  SIGNAL(clicked()), SLOT(calibrateAll()));
    connect(ui->GMALL3,  SIGNAL(clicked()), SLOT(calibrateAll()));

    connect(ui->trialReadSettingsButton, SIGNAL(clicked()), SLOT(trialReadButton()));
    connect(ui->trialWriteSettingsButton, SIGNAL(clicked()), SLOT(trialWriteButton()));

    auto layout = ui->GasMix1ButtonsLayout;
    for (int i = 0; i < layout->count(); i++)
    {
        connect(layout->itemAt(i)->widget(),  SIGNAL(clicked()), SLOT(writeButton()));
    }
    layout = ui->GasMix2ButtonsLayout;
    for (int i = 0; i < layout->count(); i++)
    {
        connect(layout->itemAt(i)->widget(),  SIGNAL(clicked()), SLOT(writeButton()));
    }
    layout = ui->GasMix3ButtonsLayout;
    for (int i = 0; i < layout->count(); i++)
    {
        connect(layout->itemAt(i)->widget(),  SIGNAL(clicked()), SLOT(writeButton()));
    }

    ui->workModeTableWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->workModeTableWidget, SIGNAL(customContextMenuRequested(QPoint)), SLOT(workTableMenu(QPoint)));
    connect(ui->workModeTableWidget->verticalHeader(), SIGNAL(sectionClicked(int)), SLOT(togglePollRow(int)));
    ui->workModeTableWidget->verticalHeader()->viewport()->installEventFilter(this);
    ui->workModeTableWidget->verticalHeader()->setToolTip(
        "Клик: включить/исключить строку из опроса. Протяжка мышью по номерам: исключить диапазон.");
    connect(ui->workModeTableWidget, SIGNAL(cellDoubleClicked(int,int)), SLOT(workOrCalibTableDoubleClicked(int,int)));
    ui->calibrationTableWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->calibrationTableWidget, SIGNAL(customContextMenuRequested(QPoint)), SLOT(calibrationTableMenu(QPoint)));
    connect(ui->calibrationTableWidget->verticalHeader(), SIGNAL(sectionClicked(int)), SLOT(togglePollRow(int)));
    ui->calibrationTableWidget->verticalHeader()->viewport()->installEventFilter(this);
    ui->calibrationTableWidget->verticalHeader()->setToolTip(
        "Клик: включить/исключить строку из опроса. Протяжка мышью по номерам: исключить диапазон.");
    connect(ui->calibrationTableWidget, SIGNAL(cellDoubleClicked(int,int)), SLOT(workOrCalibTableDoubleClicked(int,int)));
    ui->systemInfoTableWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->systemInfoTableWidget, SIGNAL(customContextMenuRequested(QPoint)), SLOT(systemInfoTableMenu(QPoint)));

    trialSettTab = ui->tabWidget->widget(0);
    settTab = ui->tabWidget->widget(1);
    sysTab = ui->tabWidget->widget(5);
    workTab = ui->tabWidget->widget(2);
    calibTab = ui->tabWidget->widget(3);
    tcompTab = ui->tabWidget->widget(4);

    activate.ActivateKeyFile();
    registered();

    initUI();
    readSettingsFile();
    initHotkeys();
    ui->layoutWidget_14->setVisible(false);
    ui->layoutWidget_3->setVisible(false);
    ui->layoutWidget_18->setVisible(false);
    ui->layoutWidget_19->setVisible(false);
    ui->layoutWidget_20->setVisible(false);
    ui->GMALL2->setVisible(false);
    ui->GMALL3->setVisible(false);
    ui->GMALL1->setText("Градуировать выбранные");
    ui->GMALL1->setToolTip("Градуировать выбранные датчики текущим ПГС");
    ui->GMALL1->setProperty("gas_enabled", false);
    ui->calibrationTableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->calibrationTableWidget->setSelectionMode(QAbstractItemView::ExtendedSelection);
    connect(ui->calibrationTableWidget->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, [this]() { updateCalibrateSelectedActionState(); });
    syncExcludedRowInteractivity();
    updateCalibrateSelectedActionState();
    applySystemInfoGroupsStyle();

    chart = new app::core::Chart(ui->plot);
}


void MainWindow::resetChartTempComp(const std::vector<app::core::points_arr>& pointsArr, bool ch4)
{
    chart->Clear();
    QString name = "Характеристика";

    if(pointsArr.empty())
    {
        chart->SetVisible(false);
        return;
    }

    for(auto points : pointsArr)
        chart->AddLine(points);

    name += ch4 ? " Метан" : " Монооксид углерода";
    chart->SetToolTip(name);

    chart->SetVisible(true);
}

void MainWindow::registered()
{
    ui->tabWidget->blockSignals(true);
    ui->tabWidget->clear();
    ui->tabWidget->insertTab(Tabs::workModeTab, workTab, "Рабочий режим");

    if (!activate.IsRegistered())
    {
        ui->tabWidget->insertTab(Tabs::settingsTab, trialSettTab, "Первичные настройки");
    }
    else
    {
        ui->tabWidget->insertTab(Tabs::settingsTab, settTab, "Первичные настройки");

        ui->tabWidget->insertTab(Tabs::calibrationTab,
                                activate.GetKeyInfo("calibration") ? calibTab : new QWidget(), "Градуировка");

        ui->tabWidget->insertTab(Tabs::tempCompTab,
                                activate.GetKeyInfo("tcomp") ? tcompTab : new QWidget(), "Темп. компенсация Метан");

        ui->tabWidget->insertTab(Tabs::systemInfoTab,
                                activate.GetKeyInfo("sysinfo") ? sysTab : new QWidget(), "Системная информация");

        ui->tabWidget->setTabEnabled(Tabs::systemInfoTab, activate.GetKeyInfo("sysinfo"));
        ui->tabWidget->setTabEnabled(Tabs::tempCompTab, activate.GetKeyInfo("tcomp"));
        ui->tabWidget->setTabEnabled(Tabs::calibrationTab, activate.GetKeyInfo("calibration"));

        ui->groupBox->setVisible(activate.GetKeyInfo("deviceclass"));
        ui->groupBox_2->setVisible(activate.GetKeyInfo("sensortype"));

        ui->lifeCounterSpinBox->setVisible(activate.GetKeyInfo("lifecounter"));
        ui->label_4->setVisible(activate.GetKeyInfo("lifecounter"));
        ui->defaultLifeButton->setVisible(activate.GetKeyInfo("lifecounter"));

        ui->thresoldTableWidget->setVisible(activate.GetKeyInfo("thresolds"));
        ui->mainTableWidget->setColumnHidden(1, !activate.GetKeyInfo("sn"));
        ui->resetCheckBox->setVisible(activate.GetKeyInfo("calibration") && activate.GetKeyInfo("tcomp"));

        ui->tempthresoldTableWidget->setVisible(activate.GetKeyInfo("tthresolds"));

    }


    ui->tabWidget->setCurrentIndex(Tabs::settingsTab);
    ui->tabWidget->blockSignals(false);
}

#include <QScopedPointer>

void MainWindow::systemInfoTableMenu(QPoint pos)
{
    auto table = ui->systemInfoTableWidget;
    uint index = table->itemAt(pos)->row();
    uint addr = 6;

    if(sgitemArr.at(addr)->GetState().Connected)
    {
        QMenu *menu=new QMenu(this);
        int mode;
        QString actionTitle = "Обнулить ";
        if(activate.GetKeyInfo("calibration"))
        {
            if(index <= 12)
            {
                actionTitle += "градуировку";
                mode = app::workflow::Mode::ResetCalibration;
            }
            else if(index <= 18)
            {
                actionTitle += "счетчики";
                mode = app::workflow::Mode::ResetCounters;
            }
            else if(index == 21)
            {
                actionTitle += "темп. поправку";
                mode = app::workflow::Mode::ResetTempData;
            }
            if(index <= 21 && index != 20 && index != 19)
            {
                QAction* action = new QAction(actionTitle, this);
                menu->addAction(action);
                connect(action, &QAction::triggered, [this, mode] { resetMenu(mode); });
            }
        }

        QAction* action = new QAction("Сброс датчика", this);
        menu->addAction(action);
        connect(action, &QAction::triggered, [this, addr] { resetDeviceMenu(addr); });
        menu->popup(table->viewport()->mapToGlobal(pos));
    }
}

void MainWindow::workTableMenu(QPoint pos)
{
    QTableWidget* table = ui->workModeTableWidget;
    uint index = table->itemAt(pos)->row();
    uint addr = index + ui->addrSpinBox3->value();

    if(!sgitemArr.at(index)->GetState().Connected) return;

    auto buff = sgitemArr.at(index)->Result();

    if(!excluded.contains(index) && buff != nullptr)
    {
        uint SN = buff->Snum;
        QMenu *menu=new QMenu(this);

        QAction* title = new QAction("Прибор № " + QString::number(SN), this);
        QAction* action1 = new QAction("Показать журналы", this);
        QAction* action2 = new QAction("Сброс", this);
        title->setEnabled(false);
        menu->addAction(title);
        menu->addSeparator();
        menu->addAction(action1);
        menu->addAction(action2);
        connect(action1, &QAction::triggered, [this, SN] { openJournalMenu(SN); });
        connect(action2, &QAction::triggered, [this, addr] { resetDeviceMenu(addr); });
        menu->popup(table->viewport()->mapToGlobal(pos));
    }
}

void MainWindow::calibrationTableMenu(QPoint pos)
{
    QTableWidget* table = ui->calibrationTableWidget;
    auto* item = table->itemAt(pos);
    if (item == nullptr)
        return;
    uint index = item->row();
    uint addr = index + ui->addrSpinBox3->value();

    if (excluded.contains(static_cast<int>(index)))
        return;

    if (!table->selectionModel()->isRowSelected(static_cast<int>(index), QModelIndex()))
    {
        table->clearSelection();
        table->selectRow(static_cast<int>(index));
    }

    if(!sgitemArr.at(index)->GetState().Connected) return;

    auto buff = sgitemArr.at(index)->Result();

    if(!excluded.contains(index) && buff != nullptr)
    {
        uint SN = buff->Snum;
        QMenu *menu = new QMenu(this);

        QAction* title = new QAction("Прибор № " + QString::number(SN), this);
        QAction* action1 = new QAction("Показать журналы", this);
        QAction* action2 = new QAction("Обнулить градуировку", this);
        QAction* action3 = new QAction("Сброс", this);
        QAction* action4 = new QAction("Градуировать выбранным ПГС", this);
        title->setEnabled(false);
        menu->addAction(title);
        menu->addSeparator();
        menu->addAction(action4);
        menu->addAction(action1);
        menu->addAction(action2);
        menu->addAction(action3);
        connect(action4, &QAction::triggered, this, &MainWindow::calibrateAll);
        connect(action1, &QAction::triggered, [this, SN] { openJournalMenu(SN); });
        connect(action2, &QAction::triggered, [this, index] { resetCalibrationMenu(index); });
        connect(action3, &QAction::triggered, [this, addr] { resetDeviceMenu(addr); });
        menu->popup(table->viewport()->mapToGlobal(pos));
    }
}


void MainWindow::initUI()
{
    ui->tabWidget->setVisible(false);

    ui->toolBar->toggleViewAction()->setEnabled(false);
    this->setFixedSize(this->size());
    this->setWindowTitle(QString("Настройка и градуировка СГИТЭм - [Версия %1.%2.%3 Сборка %4]")
                         .arg(VERSION_MAJOR)
                         .arg(VERSION_MINOR)
                         .arg(VERSION_MICRO)
                         .arg(VERSION_BUILD));

    queryStatus = new QLabel();
    queryStatus->setFixedWidth(200);
    responseStatus = new QLabel();
    responseStatus->setFixedWidth(100);
    currPort = new QLabel();
    currPort->setFixedWidth(50);
    currProtocol = new QLabel();
    currProtocol->setFixedWidth(120);
    QWidget * widget = new QWidget();
    QHBoxLayout* layout = new QHBoxLayout(widget);
    layout->addWidget(queryStatus, 0, Qt::AlignCenter);
    layout->addWidget(responseStatus, 0, Qt::AlignCenter);
    layout->addWidget(currPort, 0, Qt::AlignCenter);
    layout->addWidget(currProtocol, 0, Qt::AlignCenter);
    ui->statusBar->addWidget(widget, 1);
    setResponseNA();
    currProtocol->setText("Протокол: UNKNOWN");

    ui->workModeTableWidget->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    ui->workModeTableWidget->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    ui->workModeTableWidget->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    setupPrimarySettingsTabLayout();
}

void MainWindow::setupPrimarySettingsTabLayout()
{
    if (ui->primarySettingsTab == nullptr || ui->primarySettingsTab->layout() != nullptr)
        return;

    auto* tabLayout = new QVBoxLayout(ui->primarySettingsTab);
    tabLayout->setContentsMargins(4, 4, 4, 4);
    tabLayout->setSpacing(3);

    auto* topRowWidget = new QWidget(ui->primarySettingsTab);
    auto* topRowLayout = new QHBoxLayout(topRowWidget);
    topRowLayout->setContentsMargins(0, 0, 0, 0);
    topRowLayout->setSpacing(4);

    auto* plusMinusWidget = new QWidget(topRowWidget);
    auto* plusMinusLayout = new QVBoxLayout(plusMinusWidget);
    plusMinusLayout->setContentsMargins(0, 0, 0, 0);
    plusMinusLayout->setSpacing(1);
    plusMinusLayout->addWidget(ui->plusButton);
    plusMinusLayout->addWidget(ui->minusButton);

    topRowLayout->addWidget(ui->layoutWidget_7, 1);
    topRowLayout->addWidget(ui->layoutWidget_6, 0);
    topRowLayout->addWidget(plusMinusWidget, 0);

    tabLayout->addWidget(topRowWidget, 0);
    tabLayout->addWidget(ui->mainTableWidget, 0);
    tabLayout->addWidget(ui->thresoldTableWidget, 0);
    tabLayout->addWidget(ui->tempthresoldTableWidget, 0);
    ui->layoutWidget_2->setMinimumHeight(98);
    ui->groupBox->setMinimumHeight(94);
    ui->groupBox_2->setMinimumHeight(94);
    ui->groupBox_3->setMinimumHeight(94);
    tabLayout->addWidget(ui->layoutWidget_2, 0);
    tabLayout->addWidget(ui->layoutWidget_9, 0);
    tabLayout->addWidget(ui->layoutWidget_8, 0);

    ui->layoutWidget_8->setMinimumHeight(0);
    ui->readSettingsButton->setMinimumHeight(0);
    ui->writeSettingsButton->setMinimumHeight(0);
    ui->defaultLifeButton->setMinimumHeight(0);
    ui->horizontalLayout_4->setContentsMargins(0, 0, 0, 0);
    ui->horizontalLayout_4->setSpacing(4);
    ui->horizontalLayout_9->setContentsMargins(0, 0, 0, 0);
    ui->horizontalLayout_9->setSpacing(4);
}

void MainWindow::syncExcludedRowInteractivity()
{
    auto* sel = ui->calibrationTableWidget->selectionModel();
    if (sel != nullptr)
    {
        for (int row = 0; row < 6; ++row)
        {
            if (excluded.contains(row))
                sel->select(ui->calibrationTableWidget->model()->index(row, 0),
                            QItemSelectionModel::Deselect | QItemSelectionModel::Rows);
        }
    }

    for (int row = 0; row < 6; ++row)
    {
        const bool selectable = !excluded.contains(row);

        for (int col = 0; col < ui->calibrationTableWidget->columnCount(); ++col)
        {
            auto* item = ui->calibrationTableWidget->item(row, col);
            if (item == nullptr)
                continue;
            Qt::ItemFlags flags = item->flags();
            if (selectable)
                flags |= Qt::ItemIsSelectable;
            else
                flags &= ~Qt::ItemIsSelectable;
            item->setFlags(flags);
        }

    }

    updateCalibrateSelectedActionState();
}

void MainWindow::setRowExcluded(int row, bool exclude)
{
    if (row < 0 || row >= 6)
        return;

    if (exclude)
    {
        if (!excluded.contains(row))
            excluded.append(row);
        clearRow(ui->workModeTableWidget, row);
        clearRow(ui->calibrationTableWidget, row);
        setRowColor(ui->workModeTableWidget, row, ::ui::theme::kDisabled);
        setRowColor(ui->calibrationTableWidget, row, ::ui::theme::kDisabled);
    }
    else
    {
        excluded.removeAll(row);
        setRowColor(ui->workModeTableWidget, row, ::ui::theme::kNormal);
        setRowColor(ui->calibrationTableWidget, row, ::ui::theme::kNormal);
    }
}

void MainWindow::updateCalibrateSelectedActionState()
{
    int selectableSelectedCount = 0;
    const auto rows = ui->calibrationTableWidget->selectionModel()->selectedRows();
    for (const QModelIndex& idx : rows)
    {
        if (idx.row() >= 0 && idx.row() < 6 && !excluded.contains(idx.row()))
            ++selectableSelectedCount;
    }

    const bool enabledByGas = ui->GMALL1->property("gas_enabled").toBool();
    const bool enabled = enabledByGas && selectableSelectedCount > 0;
    ui->GMALL1->setEnabled(enabled);
    if (selectableSelectedCount == 0)
        ui->GMALL1->setToolTip("Выберите одну или несколько строк в таблице градуировки.");
}

void MainWindow::applySystemInfoGroupsStyle()
{
    auto* table = ui->systemInfoTableWidget;
    if (table == nullptr)
        return;

    const QColor group1(245, 248, 252);
    const QColor group2(251, 252, 245);
    const QColor group3(245, 251, 247);
    const QColor group4(252, 247, 245);

    auto paintRow = [table](int row, const QColor& color) {
        if (row < 0 || row >= table->rowCount())
            return;
        for (int c = 0; c < table->columnCount(); ++c)
        {
            auto* item = table->item(row, c);
            if (item != nullptr)
                item->setBackground(color);
        }
    };

    for (int row = 0; row <= 12; ++row) paintRow(row, group1);   // Градуировка
    for (int row = 13; row <= 18; ++row) paintRow(row, group2);  // Счетчики
    for (int row = 19; row <= 21; ++row) paintRow(row, group3);  // Флаги/темп.
    for (int row = 22; row <= 28; ++row) paintRow(row, group4);  // Темп. компенсация
}

void MainWindow::setResponseOk()
{
    responseStatus->setText("ОК");
    responseStatus->setStyleSheet("QLabel { color: #1a7f37; font-weight: 600; }");
}

void MainWindow::setResponseNoReply()
{
    responseStatus->setText("ОБРЫВ");
    responseStatus->setStyleSheet("QLabel { color: #b42318; font-weight: 600; }");
}

void MainWindow::setResponseNA()
{
    responseStatus->setText("N/A");
    responseStatus->setStyleSheet("QLabel { color: #667085; }");
}

void MainWindow::updateProtocolStatus(int index)
{
    const auto protocol = sgitemArr.at(index)->Protocol();
    QString label = "UNKNOWN";
    if (protocol == device::ActiveProtocol::Modern)
        label = "MODERN";
    else if (protocol == device::ActiveProtocol::Legacy)
        label = "LEGACY";
    currProtocol->setText("Протокол: " + label);
}

void MainWindow::resetAllDevicesButton()
{
    if(excluded.count() == 6) return;
    workflow.currentMode = app::workflow::Mode::ResetAllDevices;
    progresswindow* _loading = new progresswindow("Сброс датчиков", 1,this);
    _loading->show();
}

void MainWindow::openTrendWindowForRow(int row)
{
    if (row < 0 || row > 5)
        return;

    const int baseAddr = ui->addrSpinBox3->value();
    const int absoluteAddr = baseAddr + row;
    auto window = trendWindows.value(absoluteAddr);
    if (window == nullptr)
    {
        int sensorType = FLAG_CH4_TYPE;
        auto current = sgitemArr.at(row)->Result();
        if (current != nullptr)
            sensorType = current->Type.SensorType;

        window = new app::ui::trend::TrendWindow(absoluteAddr, sensorType, this);
        window->setAttribute(Qt::WA_DeleteOnClose);
        trendWindows.insert(absoluteAddr, window);
        connect(window, &QObject::destroyed, this, [this, absoluteAddr]() {
            trendWindows.remove(absoluteAddr);
        });
    }

    window->show();
    window->raise();
    window->activateWindow();
}

void MainWindow::appendTrendSample(int absoluteAddr, const domain::SgitemData& data)
{
    auto window = trendWindows.value(absoluteAddr);
    if (window == nullptr)
        return;

    window->AppendSample(static_cast<double>(data.C), data.Type.SensorType, data.iFlags.raw());
}

void MainWindow::workOrCalibTableDoubleClicked(int row, int column)
{
    Q_UNUSED(column)
    openTrendWindowForRow(row);
}

void MainWindow::resetDeviceMenu(uint addr)
{
    workflow.currentMode = app::workflow::Mode::ResetDevice;
    workflow.deviceAddr = addr;
    progresswindow* _loading = new progresswindow("Сброс датчиков", 1,this);
    _loading->show();
}

void MainWindow::resetMenu(int mode)
{
    workflow.currentMode = static_cast<app::workflow::Mode>(mode);
    LoadingWindow* _loading = new LoadingWindow(this);
    _loading->show();
}

void MainWindow::openJournalMenu(uint SN)
{
    QDesktopServices::openUrl(QUrl::fromLocalFile("./logs/" + QString::number(SN)));
}

void MainWindow::resetCalibrationMenu(uint addr)
{
    auto buff = sgitemArr.at(addr)->Result();

    if(buff == nullptr) return;

    QString text = "Вы уверены, что хотите сбросить градуировку прибора № %1?";

    int r = QMessageBox::question(this, nullptr, text.arg(buff->Snum),
                                  QMessageBox::Ok, QMessageBox::Cancel);
    if(r == QMessageBox::Ok)
    {
        workflow.currentMode = app::workflow::Mode::ResetCalibration;
        workflow.deviceAddr = addr;
        LoadingWindow* _loading = new LoadingWindow(this);
        _loading->show();
    }
}

void MainWindow::openJournalButton()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile("./logs"));
}

void MainWindow::tempCorrButton()
{
    if(excluded.count() != 6)
    {
        resetWriteTempState();
        workflow.currentMode = app::workflow::Mode::WriteTempData;
        progresswindow* _loading = new progresswindow("Корректировка температуры", 6 - excluded.count(), this);
        _loading->show();
    }
}

void MainWindow::resetWriteTempState()
{
    workflow.resetWriteTempState();
}

void MainWindow::resetWriteCalibState()
{
    workflow.resetWriteCalibState();
}

void MainWindow::resetWriteCalibAllState()
{
    workflow.resetWriteCalibAllState();
    if (selectionCalibrationInProgress)
    {
        excluded = excludedBackupForSelection;
        excludedBackupForSelection.clear();
        selectionCalibrationInProgress = false;
        if (ui->tabWidget->currentIndex() == Tabs::workModeTab)
            rowsColorRedraw(ui->workModeTableWidget);
        else if (ui->tabWidget->currentIndex() == Tabs::calibrationTab)
            rowsColorRedraw(ui->calibrationTableWidget);
        syncExcludedRowInteractivity();
        gasMixRadionButtons();
    }
}

void MainWindow::resetWorkflowState()
{
    workflow.resetWorkflowState();
}

void MainWindow::handleWriteTempDataMode(int addr)
{
    int& state = workflow.state.writeTempState;
    int& index = workflow.state.writeTempCount;
    const int temp = ui->TempSpinBox->value();

    if(excluded.count() == 6)
    {
        resetWriteTempState();
        workflow.currentMode = app::workflow::Mode::SendRequestData;
        emit endDataSending();
        return;
    }

    if (state == 0)
    {
        while(index < 6 && excluded.contains(index))
            ++index;

        if(index >= 6)
        {
            resetWriteTempState();
            workflow.currentMode = app::workflow::Mode::SendRequestData;
            workflow.pollIndex = 0;
            emit endDataSending();
            return;
        }

        while(index <= 5)
        {
            if(sgitemArr.at(index)->GetState().Connected)
            {
                sgitemArr.at(index)->GetData();
                ++state;
                return;
            }

            if(!excluded.contains(index))
                dataSent(QString("Датчик %1 не найден").arg(addr + index), false);
            ++index;
        }

        return;
    }

    sgitemArr.at(index)->SetTempCorr(temp);
    dataSent("Данные отправлены датчику " + QString::number(addr + index), true);
    state = 0;
    ++index;
}

void MainWindow::handleWriteCalibMode()
{
    uint& state = workflow.state.writeCalibState;
    const auto currentState = sgitemArr.at(workflow.deviceAddr)->GetState();

    if (!currentState.Connected)
    {
        verifyData(false);
        resetWriteCalibState();
        workflow.currentMode = app::workflow::Mode::SendRequestData;
        workflow.pollIndex = 0;
        return;
    }

    if (state == 0)
    {
        sgitemArr.at(workflow.deviceAddr)->GetData();
        ++state;
        return;
    }

    if (currentState.Bisy)
        return;

    resetWriteCalibState();
    const bool noerr = currentState.NoError;
    auto buff = noerr ? sgitemArr.at(workflow.deviceAddr)->Result() : nullptr;
    if(buff != nullptr)
    {
        auto items = getTableItems<numeric::fixed>(
                    buff->Type.SensorType == FLAG_CO_TYPE ? ui->carbonMonoxideTableWidget : ui->methaneTableWidget);

        if(currentGasMix == GasMix1)
            sgitemArr.at(workflow.deviceAddr)->SetGasMixSettings1(items->at(0).value , activate.GetOrgID());
        else if(currentGasMix == GasMix2)
            sgitemArr.at(workflow.deviceAddr)->SetGasMixSettings2(items->at(1).value , activate.GetOrgID());
        else if(buff->Type.SensorType == FLAG_CH4_TYPE && currentGasMix == GasMix3)
            sgitemArr.at(workflow.deviceAddr)->SetGasMixSettings3(items->at(2).value , activate.GetOrgID());
        workflow.currentMode = app::workflow::Mode::WaitWriteOk;
    }
    else
    {
        verifyData(false);
        workflow.currentMode = app::workflow::Mode::SendRequestData;
        workflow.pollIndex = 0;
    }
}

void MainWindow::handleWriteCalibAllMode(int addr)
{
    uint& state = workflow.state.writeCalibAllState;
    int& index = workflow.state.writeCalibAllCount;

    if(state == 0)
    {
        if(excluded.count() == 6)
        {
            resetWriteCalibAllState();
            workflow.currentMode = app::workflow::Mode::SendRequestData;
            workflow.pollIndex = 0;
            emit endDataSending();
            return;
        }

        ++index;
        while(index <= 5 && excluded.contains(index))
            ++index;

        if(index >= 6)
        {
            resetWriteCalibAllState();
            workflow.currentMode = app::workflow::Mode::SendRequestData;
            workflow.pollIndex = 0;
            emit endDataSending();
            return;
        }

        while(index <= 5)
        {
            if(sgitemArr.at(index)->GetState().Connected)
            {
                sgitemArr.at(index)->GetData();
                ++state;
                return;
             }

            if(!excluded.contains(index))
                dataSent(QString("Датчик %1 не найден").arg(addr + index), false);
            ++index;
        }
        return;
    }

    if (state == 1)
    {
        if (sgitemArr.at(index)->GetState().Bisy)
            return;

        ++state;
        if(sgitemArr.at(index)->GetState().NoError)
        {
            auto buff = sgitemArr.at(index)->Result();
            if(buff == nullptr)
            {
                dataSent(QString("Датчик %1 не найден ").arg(addr + index), false);
            }
            else
            {
                auto items = getTableItems<numeric::fixed>(
                            buff->Type.SensorType == FLAG_CO_TYPE ? ui->carbonMonoxideTableWidget : ui->methaneTableWidget);

                if(currentGasMix == GasMix1)
                    sgitemArr.at(index)->SetGasMixSettings1(items->at(GasMix1).value, activate.GetOrgID());
                else if(currentGasMix == GasMix2)
                    sgitemArr.at(index)->SetGasMixSettings2(items->at(GasMix2).value, activate.GetOrgID());
                else if(buff->Type.SensorType == FLAG_CH4_TYPE && currentGasMix == GasMix3)
                    sgitemArr.at(index)->SetGasMixSettings3(items->at(GasMix3).value, activate.GetOrgID());
            }
        }
        else
        {
            dataSent(QString("Датчик %1 не найден ").arg(addr + index), false);
            state = 0;
        }
        return;
    }

    if(sgitemArr.at(index)->GetState().NoError)
        dataSent("Отградуирован датчик " + QString::number(addr + index), true);
    else
        dataSent("Ошибка подтверждения от датчика " + QString::number(addr + index), false);
    state = 0;
}

void MainWindow::togglePollRow(int row)
{
    if (suppressNextHeaderClick)
    {
        suppressNextHeaderClick = false;
        return;
    }

    if (row < 0 || row >= 6)
        return;

    const bool nowExcluded = !excluded.contains(row);
    setRowExcluded(row, nowExcluded);

    const int tabIndex = ui->tabWidget->currentIndex();
    if (tabIndex == Tabs::workModeTab)
        rowsColorRedraw(ui->workModeTableWidget);
    else if (tabIndex == Tabs::calibrationTab)
        rowsColorRedraw(ui->calibrationTableWidget);
    syncExcludedRowInteractivity();

    if (tabIndex == Tabs::calibrationTab)
        gasMixRadionButtons();
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    QHeaderView* header = nullptr;
    if (watched == ui->workModeTableWidget->verticalHeader()->viewport())
        header = ui->workModeTableWidget->verticalHeader();
    else if (watched == ui->calibrationTableWidget->verticalHeader()->viewport())
        header = ui->calibrationTableWidget->verticalHeader();
    if (header == nullptr)
        return QMainWindow::eventFilter(watched, event);

    if (event->type() == QEvent::MouseButtonPress)
    {
        auto* me = static_cast<QMouseEvent*>(event);
        if (me->button() == Qt::LeftButton)
        {
            const int row = header->logicalIndexAt(me->position().toPoint());
            if (row >= 0 && row < 6)
            {
                headerDragSelectionActive = true;
                headerDragStartRow = row;
                headerDragEndRow = row;
                activeHeaderForDrag = header;
            }
        }
    }
    else if (event->type() == QEvent::MouseMove)
    {
        if (headerDragSelectionActive && activeHeaderForDrag == header)
        {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->buttons() & Qt::LeftButton)
            {
                const int row = header->logicalIndexAt(me->position().toPoint());
                if (row >= 0 && row < 6)
                    headerDragEndRow = row;
            }
        }
    }
    else if (event->type() == QEvent::MouseButtonRelease)
    {
        auto* me = static_cast<QMouseEvent*>(event);
        if (headerDragSelectionActive && activeHeaderForDrag == header && me->button() == Qt::LeftButton)
        {
            const int start = std::min(headerDragStartRow, headerDragEndRow);
            const int end = std::max(headerDragStartRow, headerDragEndRow);
            headerDragSelectionActive = false;
            activeHeaderForDrag = nullptr;

            if (start >= 0 && end >= 0 && end - start >= 1)
            {
                suppressNextHeaderClick = true;
                for (int row = start; row <= end; ++row)
                    setRowExcluded(row, true);

                const int tabIndex = ui->tabWidget->currentIndex();
                if (tabIndex == Tabs::workModeTab)
                    rowsColorRedraw(ui->workModeTableWidget);
                else if (tabIndex == Tabs::calibrationTab)
                    rowsColorRedraw(ui->calibrationTableWidget);
                syncExcludedRowInteractivity();
                if (tabIndex == Tabs::calibrationTab)
                    gasMixRadionButtons();
            }
        }
    }

    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::tabChanged(int index)
{
    if(index != Tabs::workModeTab && index != Tabs::calibrationTab)
    {
        for (auto& sgitem : sgitemArr)
            sgitem->Disconnect();
    }
    else
    {
        sgitemArr.at(6)->Disconnect();
    }

    QTableWidget* table;
    switch(index)
    {
        case Tabs::workModeTab:
            table = ui->workModeTableWidget;
            workTableResetVHeader(false);
            ui->actionResetDevices->setVisible(true);
            workflow.currentMode = app::workflow::Mode::SendRequestData;
            timer2->start();
            break;
        case Tabs::calibrationTab:
            table = ui->calibrationTableWidget;
            calibTableResetVHeader(false);
            ui->actionResetDevices->setVisible(true);
            workflow.currentMode = app::workflow::Mode::SendRequestData;
            timer2->start();
            break;
        case Tabs::systemInfoTab:
            table = ui->systemInfoTableWidget;
            ui->actionResetDevices->setVisible(false);
            workflow.currentMode = app::workflow::Mode::SendRequestData;
            break;
        default:
            ui->actionResetDevices->setVisible(false);
            workflow.currentMode = app::workflow::Mode::SendRequestData;
            return;
            break;
    }

    for (int i = 0; i < table->rowCount(); i++)
    {
        clearRow(table, i);
    }

    workflow.pollIndex = 0;
    if(index != Tabs::systemInfoTab)
        rowsColorRedraw(table);
    if(index == Tabs::workModeTab || index == Tabs::calibrationTab)
        syncExcludedRowInteractivity();
    if(index == Tabs::calibrationTab)
        gasMixRadionButtons();
}

void MainWindow::workTableResetVHeader(bool clear)
{
    int row = ui->addrSpinBox2->value();

    for(int i = 0; i < ui->workModeTableWidget->rowCount(); i++)
    {
        QString str = clear ? "" : QString::number(row++);
        ui->workModeTableWidget->verticalHeaderItem(i)->setText(str);
    }
}

void MainWindow::calibTableResetVHeader(bool clear)
{
    int row = ui->addrSpinBox3->value();

    for(int i = 0; i < ui->calibrationTableWidget->rowCount(); i++)
    {
        QString str = clear ? "" : QString::number(row++);
        ui->calibrationTableWidget->verticalHeaderItem(i)->setText(str);
    }
}

void MainWindow::addrSpinChanged2(int value)
{
    Q_UNUSED(value);
    sgitemArr.at(6)->Disconnect();
}

void MainWindow::addrSpinChanged(int value)
{
    ui->addrSpinBox2->setValue(value);
    ui->addrSpinBox3->setValue(value);

    for(auto& sgitem : sgitemArr)
        sgitem->Disconnect();

    tabChanged(ui->tabWidget->currentIndex());

  //  tabChanged(Tabs::calibrationTab);
  //  tabChanged(Tabs::systemInfoTab);
  //  tabChanged(Tabs::workModeTab);

    workTableResetVHeader();
    calibTableResetVHeader();
}

void MainWindow::plusButton()
{
    uint addr = ui->mainTableWidget->item(0, 0)->text().toInt();
    uint sn = ui->mainTableWidget->item(0, 1)->text().toInt();

    if(addr < 255) addr++;
    if(sn < 65535) sn++;

    ui->mainTableWidget->item(0, 0)->setText(QString::number(addr));
    ui->mainTableWidget->item(0, 1)->setText(QString::number(sn));
}

void MainWindow::minusButton()
{
    uint addr = ui->mainTableWidget->item(0, 0)->text().toInt();
    uint sn = ui->mainTableWidget->item(0, 1)->text().toInt();

    if(addr > 1) addr--;
    if(sn > 1) sn--;

    ui->mainTableWidget->item(0, 0)->setText(QString::number(addr));
    ui->mainTableWidget->item(0, 1)->setText(QString::number(sn));
}

void MainWindow::calibrateAll()
{
    if(!calibTableOk)
        return;

    QVector<int> selectedRows;
    const auto selected = ui->calibrationTableWidget->selectionModel()->selectedRows();
    for (const QModelIndex& idx : selected)
    {
        const int row = idx.row();
        if (row >= 0 && row < 6 && !selectedRows.contains(row))
            selectedRows.append(row);
    }
    std::sort(selectedRows.begin(), selectedRows.end());
    if (selectedRows.isEmpty())
        return;

    excludedBackupForSelection = excluded;
    selectionCalibrationInProgress = true;
    excluded.clear();
    for (int i = 0; i < 6; ++i)
    {
        if (!selectedRows.contains(i))
            excluded.append(i);
    }

    progresswindow* _loading = new progresswindow("Градуировка датчиков", selectedRows.count(), this);
    _loading->show();
    resetWriteCalibAllState();
    workflow.currentMode = app::workflow::Mode::WriteCalibAll;
}

void MainWindow::trialReadButton()
{
    if(!sgitemArr.at(6)->GetState().Connected) return;
    auto buff = sgitemArr.at(6)->Result();
    if (buff != nullptr)
    {
        ui->trialValveCheckBox->setChecked(buff->Valv&1);
        ui->trialAddrSpinBox->setValue(buff->Nnum);
    }
}

void MainWindow::trialWriteButton()
{

    LoadingWindow* _loading = new LoadingWindow(this);
    _loading->show();
    newSettings.flags = {};
    newSettings.Valv = ui->trialValveCheckBox->isChecked();
    newSettings.flags.Valve = true;
    newSettings.Nnum = ui->trialAddrSpinBox->value();
    workflow.currentMode = app::workflow::Mode::WriteSettings;
}

void MainWindow::writeButton()
{
    LoadingWindow* _loading = new LoadingWindow(this);
    _loading->show();
    if(ui->tabWidget->currentIndex() == Tabs::settingsTab)
    {
        if (!settingsTableOK)
        {
            verifyData(false);
            return;
        }

        newSettings.flags = {};


        if(activate.GetKeyInfo("lifecounter"))
        {
            newSettings.Livecnt = ui->lifeCounterSpinBox->value();
            newSettings.flags.LiveCounter = true;
        }

        newSettings.Valv = ui->valveRadioButton->isChecked();
        newSettings.flags.Valve = true;


        auto items1 = getTableItems<int>(ui->mainTableWidget);
        newSettings.Nnum = items1->at(0).value;
        if(activate.GetKeyInfo("sn"))
        {
            newSettings.Snum = items1->at(1).value;
            newSettings.flags.SerialNumber = true;
        }

        auto items2 = getTableItems<numeric::fixed>(ui->thresoldTableWidget);

        if(activate.GetKeyInfo("thresolds"))
        {
            newSettings.P1 = items2->at(0).value;
            newSettings.P2 = items2->at(1).value;
            newSettings.Pr = items2->at(2).value;
            newSettings.flags.Thresolds = true;
        }

        auto items3 = getTableItems<int>(ui->tempthresoldTableWidget);
        if(activate.GetKeyInfo("tthresolds"))
        {
            newSettings.tP1 = items3->at(0).value;
            newSettings.tP2 = items3->at(1).value;
            newSettings.flags.TempThresolds = true;
        }
        if(activate.GetKeyInfo("sensortype"))
        {
            if(ui->methaneRadioButton->isChecked())
                newSettings.Type.SensorType = FLAG_CH4_TYPE;
            else
                newSettings.Type.SensorType = FLAG_CO_TYPE;
            newSettings.flags.SensorType = true;
        }

        if(activate.GetKeyInfo("deviceclass"))
        {
            if(ui->industrialRadioButton->isChecked())
                newSettings.Type.DeviceClass = FLAG_INDUSTRIAL;
            else
                newSettings.Type.DeviceClass = FLAG_DOMESTIC;
            newSettings.flags.DeviceClass = true;
        }

        if(ui->resetCheckBox->isChecked() &&
           activate.GetKeyInfo("calibration") &&
           activate.GetKeyInfo("tcomp"))
        {
             newSettings.flags.ResetCalibration = true;
             newSettings.flags.ResetTCompensation = true;
             newSettings.flags.ResetCounters = true;
             newSettings.flags.ResetTempCorr = true;
        }

        workflow.currentMode = app::workflow::Mode::WriteSettings;
    }
    else if(ui->tabWidget->currentIndex() == Tabs::tempCompTab)
    {
        auto items1 = getTableItems<int8_t>(ui->tempcompTableWidget);
        auto items2 = getTableItems<numeric::fixed>(ui->coeffcompTableWidget);
        newTCompSettings.temp1 = items1->at(0).value;
        newTCompSettings.temp2 = items1->at(1).value;
        newTCompSettings.temp3 = items1->at(2).value;

        newTCompSettings.tempC1 = items2->at(1).value;
        newTCompSettings.tempC2 = items2->at(2).value;
        newTCompSettings.tempC3 = items2->at(3).value;
        newTCompSettings.tempC4 = items2->at(0).value;
        workflow.currentMode = app::workflow::Mode::WriteSettings;
    }
    else
    {
            workflow.deviceAddr = sender()->property("row").toUInt();

        resetWriteCalibState();
        workflow.currentMode = app::workflow::Mode::WriteCalib;
    }
}

void MainWindow::readTCompSettingsButton()
{
    int addr = ui->addrSpinBox5->value();
    int index = 6;
    auto buff = sgitemArr.at(index)->Result();
    std::vector<app::core::points_arr> arr;
    bool connected = sgitemArr.at(index)->GetState().Connected;
    const auto caps = sgitemArr.at(index)->Capabilities();
    const bool hasTempComp = caps.supportsTempCompWrite;

    auto table_t = ui->tempcompTableWidget;
    auto table_c = ui->coeffcompTableWidget;
    table_t->blockSignals(true);
    table_c->blockSignals(true);

    if (connected && buff != nullptr)
    {
        if (hasTempComp)
        {
            table_t->item(0, 0)->setText(QString::number(buff->tcT0));
            table_t->item(0, 1)->setText(QString::number(buff->tcT1));
            table_t->item(0, 2)->setText(QString::number(buff->tcT2));
            table_c->item(0, 1)->setText(QString::fromStdString(buff->tcC0.toString(4)));
            table_c->item(0, 2)->setText(QString::fromStdString(buff->tcC1.toString(4)));
            table_c->item(0, 3)->setText(QString::fromStdString(buff->tcC2.toString(4)));
            table_c->item(0, 0)->setText(QString::fromStdString(buff->tcC3.toString(4)));
        }
        else
        {
            table_t->item(0, 0)->setText("N/A");
            table_t->item(0, 1)->setText("N/A");
            table_t->item(0, 2)->setText("N/A");
            table_c->item(0, 0)->setText("N/A");
            table_c->item(0, 1)->setText("N/A");
            table_c->item(0, 2)->setText("N/A");
            table_c->item(0, 3)->setText("N/A");
        }

        bool ch4 = buff->Type.SensorType == FLAG_CH4_TYPE;

        bool noerr = buff->PGS0 != 0 && buff->PGS1 != 0;

        app::core::points_arr points;
        if(hasTempComp && ch4 && noerr)
        {
            points = {};
            points.points << QPointF(-buff->B1 / buff->A1, 0);
            points.points << QPointF(buff->uPGS0, buff->PGS0);
            points.points << QPointF(buff->uPGS1, buff->PGS1);
            points.points << QPointF(buff->uPGS2, buff->PGS2);
            points.color = Qt::black;
            points.name = "CH4";
            arr.push_back(points);
        }
        else if (noerr)
        {
             points.points << QPointF(-buff->B1 / buff->A1, 0);
             points.points << QPointF(buff->uPGS0, buff->PGS0);
             points.points << QPointF(buff->uPGS1, buff->PGS1);
             points.color = Qt::black;
             points.name = "CO";
             arr.push_back(points);
        }

        resetChartTempComp(arr, ch4);
    }
    else
    {
        table_t->item(0, 0)->setText("0");
        table_t->item(0, 1)->setText("0");
        table_t->item(0, 2)->setText("0");
        table_c->item(0, 0)->setText("0");
        table_c->item(0, 1)->setText("0");
        table_c->item(0, 2)->setText("0");
        table_c->item(0, 3)->setText("0");
        resetChartTempComp(arr, false);
    }
    table_t->blockSignals(false);
    table_c->blockSignals(false);
    verifyTempCompTab();

}

void MainWindow::readSettingsButton()
{
    int addr = ui->addrSpinBox1->value();
    int index = 6;
    auto buff = sgitemArr.at(index)->Result();
    const auto caps = sgitemArr.at(index)->Capabilities();
    const bool hasExtendedInfo = caps.supportsExtendedSystemInfo;
    const bool hasTempThresholds = caps.supportsTempThresholds;
    if (buff != nullptr)
    {
        if (hasExtendedInfo)
            ui->versionLabel->setText(QString("%1.%2.%3").arg(buff->vMaj).arg(buff->vMin).arg(buff->vBuild));
        else
            ui->versionLabel->setText(QString("%1.%2 (limited)").arg(buff->vMaj).arg(buff->vMin));
        ui->mainTableWidget->item(0, 0)->setText(QString::number(buff->Nnum));
        ui->mainTableWidget->item(0, 1)->setText(QString::number(buff->Snum));
        setThresoldTableItem(ThresoldTable::Thresold1, QString::fromStdString(buff->P1));
        setThresoldTableItem(ThresoldTable::Thresold2, QString::fromStdString(buff->P2));
        setThresoldTableItem(ThresoldTable::Overload, QString::fromStdString(buff->Pr));

        ui->lifeCounterSpinBox->setValue(buff->Livecnt);

        if(buff->Valv)
            ui->valveRadioButton->setChecked(true);
        else
            ui->noValveRadioButton->setChecked(true);

        if(buff->Type.DeviceClass == FLAG_DOMESTIC)
            ui->domesticRadioButton->setChecked(true);
        else
            ui->industrialRadioButton->setChecked(true);

        if(buff->Type.SensorType == FLAG_CO_TYPE)
        {
            ui->carbonMonoxideRadioButton->setChecked(true);
            ui->tempthresoldTableWidget->setVisible(false);
        }
        else
        {
            ui->methaneRadioButton->setChecked(true);
            if(activate.GetKeyInfo("tthresolds"))
                ui->tempthresoldTableWidget->setVisible(true);
        }

        if (hasTempThresholds)
        {
            setTempThresoldTableItem(ThresoldTable::Thresold1, buff->tP1);
            setTempThresoldTableItem(ThresoldTable::Thresold2, buff->tP2);
        }
        else
        {
            setTempThresoldTableItem(ThresoldTable::Thresold1, 40);
            setTempThresoldTableItem(ThresoldTable::Thresold2, 70);
        }

        setttingsTabChanged();
    }
    else
    {
        ui->versionLabel->setText("n/a");
        ui->mainTableWidget->item(0, 0)->setText("0");
        ui->mainTableWidget->item(0, 1)->setText("0");
        setThresoldTableItem(ThresoldTable::Thresold1, 0);
        setThresoldTableItem(ThresoldTable::Thresold2, 0);
        setThresoldTableItem(ThresoldTable::Overload, 0);
        setTempThresoldTableItem(ThresoldTable::Thresold1, 0);
        setTempThresoldTableItem(ThresoldTable::Thresold2, 0);
    }
}

void MainWindow::initHotkeys()
{
    keyCtrlTab = new QShortcut(this);
    keyCtrlTab->setKey(Qt::CTRL | Qt::Key_Tab);
    connect(keyCtrlTab, SIGNAL(activated()), SLOT(nextTab()));
}

void MainWindow::nextTab()
{
    int count = ui->tabWidget->count();
    int index = ui->tabWidget->currentIndex();
    if(index == count - 1)
        ui->tabWidget->setCurrentIndex(0);
    else
        ui->tabWidget->setCurrentIndex(++index);
}

void MainWindow::readSettingsFile()
{
    mySettings = new app::core::Settings();

    setGasMixTableItem(GasType::Methane, GasMixTable::GasMix1, QString::number(mySettings->MethaneGasMix1));
    setGasMixTableItem(GasType::Methane, GasMixTable::GasMix2, QString::number(mySettings->MethaneGasMix2));
    setGasMixTableItem(GasType::Methane, GasMixTable::GasMix3, QString::number(mySettings->MethaneGasMix3));
    setGasMixTableItem(GasType::CarbonMonoxide, GasMixTable::GasMix1,
                       QString::number(mySettings->CarbonMonoxideGasMix1));
    setGasMixTableItem(GasType::CarbonMonoxide, GasMixTable::GasMix2,
                       QString::number(mySettings->CarbonMonoxideGasMix2));
}

void MainWindow::gasMixRadionButtons()
{
    if(!calibTableOk)
    {
        setEnabledGasMixButtons(currentGasMix, false);
        setEnabledGasMixAllButton(currentGasMix, false);
        return;
    }

    int _currentGasMix;
    if(ui->setGasMix1RadioButton->isChecked())
        _currentGasMix = GasMixTable::GasMix1;
    if(ui->setGasMix2RadioButton->isChecked())
        _currentGasMix = GasMixTable::GasMix2;
    if(ui->setGasMix3RadioButton->isChecked())
        _currentGasMix = GasMixTable::GasMix3;

    if(currentGasMix != _currentGasMix)
    {
        setEnabledGasMixButtons(currentGasMix, false);
        setEnabledGasMixAllButton(currentGasMix, false);
    }
    currentGasMix = _currentGasMix;
    setEnabledGasMixAllButton(_currentGasMix, true);

    for(int i = 0; i < 6; i++)
    {
        if(!sgitemArr.at(i)->GetState().Connected || excluded.contains(i))
            setEnabledGasMixButton(i, currentGasMix, false);
        else
        {
            if(sgitemArr.at(i)->GetGasType() == FLAG_CO_TYPE &&
                    currentGasMix == GasMixTable::GasMix3)
                setEnabledGasMixButton(i, currentGasMix, false);
            else
                setEnabledGasMixButton(i, currentGasMix, true);
        }
    }
}

void MainWindow::setEnabledGasMixAllButton(int gasMix, bool enable)
{
    QString pgs = "ПГС 1";
    if (gasMix == GasMixTable::GasMix2)
        pgs = "ПГС 2";
    else if (gasMix == GasMixTable::GasMix3)
        pgs = "ПГС 3";

    ui->GMALL1->setToolTip("Градуировать выбранные датчики " + pgs);
    ui->GMALL1->setProperty("gas_enabled", enable);
    updateCalibrateSelectedActionState();
}

void MainWindow::typeGasDetector()
{
    if(ui->carbonMonoxideRadioButton->isChecked())
    {
        setThresoldTableItem(ThresoldTable::Thresold1, QString::number(mySettings->CarbonMonoxideThresold1));
        setThresoldTableItem(ThresoldTable::Thresold2, QString::number(mySettings->CarbonMonoxideThresold2));
        setThresoldTableItem(ThresoldTable::Overload, QString::number(mySettings->CarbonMonoxideOverload));
        ui->tempthresoldTableWidget->setVisible(false);
    }
    else
    {
        setThresoldTableItem(ThresoldTable::Thresold1, QString::number(mySettings->MethaneThresold1));
        setThresoldTableItem(ThresoldTable::Thresold2, QString::number(mySettings->MethaneThresold2));
        setThresoldTableItem(ThresoldTable::Overload, QString::number(mySettings->MethaneOverload));
        ui->tempthresoldTableWidget->setVisible(activate.GetKeyInfo("tthresolds"));
        setTempThresoldTableItem(ThresoldTable::Thresold1, 40);
        setTempThresoldTableItem(ThresoldTable::Thresold2, 70);
    }
}

void MainWindow::defaultButton()
{
    ui->lifeCounterSpinBox->setValue(::ui::theme::kDefaultLife);
}

void MainWindow::setThresoldTableItem(int indexColumn, const QString& value)
{
    ui->thresoldTableWidget->item(0, indexColumn)->setText(value);
}

void MainWindow::setTempThresoldTableItem(int indexColumn, int value)
{
    ui->tempthresoldTableWidget->item(0, indexColumn)->setText(QString::number(value));
}

void MainWindow::setGasMixTableItem(int type, int indexColumn, const QString& value)
{
    switch(type)
    {
    case GasType::Methane:
        ui->methaneTableWidget->item(0, indexColumn)->setText(value);
        break;
    case GasType::CarbonMonoxide:
        ui->carbonMonoxideTableWidget->item(0, indexColumn)->setText(value);
        break;
    }
}

void MainWindow::setItemColor(QTableWidgetItem* item, QColor color)
{
    if(item != nullptr)
        item->setBackground(color);
}

bool MainWindow::verifyMainTable(bool withoutSN)
{
    auto table = ui->mainTableWidget;
    table->blockSignals(true);
    auto items = getTableItems<int>(table);
    bool ok = true;

    if(items->at(0).ok &&
            Range<int>(0, 247).IsRange(items->at(0).value))
    {
        setItemColor(items->at(0).item, ::ui::theme::kNormal);
    }
    else
    {
        setItemColor(items->at(0).item, ::ui::theme::kError);
        ok = false;
    }

    if(!withoutSN)
    {
        if(items->at(1).ok &&
                Range<int>(0, 65535).IsRange(items->at(1).value))
        {
            setItemColor(items->at(1).item, ::ui::theme::kNormal);
        }
        else
        {
            setItemColor(items->at(1).item, ::ui::theme::kError);
            ok = false;
        }
    }

    ui->plusButton->setEnabled(ok);
    ui->minusButton->setEnabled(ok);
    table->blockSignals(false);
    return ok;
}

bool MainWindow::verifyTempThresoldTable()
{
    auto table = ui->tempthresoldTableWidget;
    table->blockSignals(true);

    auto items = getTableItems<int>(table);
    bool ok = true;

    for(auto item : *items)
    {
        if(!item.ok || item.value > 127 || item.value < -127)
        {
            setItemColor(item.item, ::ui::theme::kError);
            ok = false;
        }
        else
        {
            setItemColor(item.item, ::ui::theme::kNormal);
        }
    }

    if(items->at(0).value >= items->at(1).value)
    {
        setItemColor(items->at(0).item, ::ui::theme::kError);
        setItemColor(items->at(1).item, ::ui::theme::kError);
        ok  = false;
    }

    table->blockSignals(false);
    return ok;
}

bool MainWindow::verifyThresoldTable()
{
    ui->thresoldTableWidget->blockSignals(true);
    QTableWidget* table = ui->thresoldTableWidget;

    auto items = getTableItems<numeric::fixed>(table);

    // Проверка возрастающей последовательности
    bool ok = true;
    for(int i = 0; i < (int)items->size(); i++){
        auto& current = items->at(i);
        auto& preview = items->at(i ? i - 1 : i);

        if(current.value < 0 || !current.ok)
        {
            ok = false;
            break;
        }

        if(i > 0 && current.value <= preview.value)
        {
            ok = false;
            break;
        }
    }

    for(auto& i : *items)
        setItemColor(i.item, ok ? ::ui::theme::kNormal : ::ui::theme::kError);

    ui->thresoldTableWidget->blockSignals(false);
    return ok;
}


void MainWindow::setttingsTabChanged()
{
    ui->writeSettingsButton->setEnabled(verifySettingsTab());
}

bool MainWindow::verifySettingsTab()
{
    bool ok = verifyMainTable(!activate.GetKeyInfo("sn"));
    if(activate.GetKeyInfo("thresolds"))
        ok &= verifyThresoldTable();
    ok &= (ui->valveRadioButton->isChecked() || ui->noValveRadioButton->isChecked());
    if(activate.GetKeyInfo("deviceclass"))
        ok &= (ui->domesticRadioButton->isChecked() || ui->industrialRadioButton->isChecked());
    if(activate.GetKeyInfo("sensortype"))
        ok &= (ui->carbonMonoxideRadioButton->isChecked() || ui->methaneRadioButton->isChecked());
    if(ui->methaneRadioButton->isChecked() && activate.GetKeyInfo("tthresolds"))
            ok &= verifyTempThresoldTable();

    settingsTableOK = ok;
    return ok;
}

void MainWindow::verifyCalibrationTab()
{
    bool ok = verifyCarbonMonoxideTable() & verifyMethaneTable();
    if (ok)
        mySettings->saveSettings();
    calibTableOk = ok;
    gasMixRadionButtons();
}

void MainWindow::verifyTempCompTab()
{
    bool ok = true;
    auto* table_coeff = ui->coeffcompTableWidget;
    auto* table_temp = ui->tempcompTableWidget;

    table_coeff->blockSignals(true);
    table_temp->blockSignals(true);

    auto table_coeff_items = getTableItems<float>(table_coeff, 0);

    for(auto item : *table_coeff_items)
    {
        if(item.value <= 0 || !item.ok)
        {
            setItemColor(item.item, ::ui::theme::kError);
            ok = false;
        }
        else
        {
            setItemColor(item.item, ::ui::theme::kNormal);
        }
    }    

    auto table_temp_items = getTableItems<int>(table_temp, 0);

    // Проверка возрастающей последовательности
    for(int i = 0; i < (int)table_temp_items->size(); i++){
        auto& current = table_temp_items->at(i);
        auto& preview = table_temp_items->at(i ? i - 1 : i);

        if(current.value < 0 || !current.ok)
        {
            ok = false;
            break;
        }

        if(i > 0 && current.value <= preview.value)
        {
            ok = false;
            break;
        }
    }

    for(auto& i : *table_temp_items)
        setItemColor(i.item, ok ? ::ui::theme::kNormal : ::ui::theme::kError);

    table_coeff->blockSignals(false);
    table_temp->blockSignals(false);
    ui->writeTCompSettingsButton->setEnabled(ok);
}

template <typename T>
std::unique_ptr<std::vector<TableItem<T>>> MainWindow::getTableItems(QTableWidget* table, int row)
{
    int columnCount = table->columnCount();
    auto items = std::unique_ptr<std::vector<TableItem<T>>>(new std::vector<TableItem<T>>());

    for(int i = 0; i < columnCount; i++ )
    {
        QTableWidgetItem* tableItem = table->item(row, i);

        TableItem<T> item;
        if (typeid(T) == typeid(int))
            item.value = QLocale::c().toInt(tableItem->text(), &item.ok);
        else if (typeid(T) == typeid(numeric::fixed))
        {
            item.ok = true;
            try
            {
                item.value = numeric::fixed(tableItem->text().trimmed().toStdString());
            }
            catch(...)
            {
                item.ok = false;
            }
        }
        else
            item.value = QLocale::c().toFloat(tableItem->text(), &item.ok);
        item.item = tableItem;
        if (item.ok)
            item.ok = (item.value >= 0);
        items->push_back(item);
    }
    return items;
}

bool MainWindow::verifyCarbonMonoxideTable()
{
    auto table = ui->carbonMonoxideTableWidget;
    table->blockSignals(true);
    bool ok = true;
    auto items = getTableItems<numeric::fixed>(table);

    typedef numeric::fixed fixed;
    std::array<Range<fixed>, 2> range = {
        Range<fixed>(CarbonMonoxideGasMix1Min, CarbonMonoxideGasMix1Max),
        Range<fixed>(CarbonMonoxideGasMix2Min, CarbonMonoxideGasMix2Max)
    };

    // Проверка возрастающей последовательности
    for(int i = 0; i < (int)items->size(); i++){

        auto& current = items->at(i);
        auto& preview = items->at(i ? i - 1 : i);

        if(current.value < 0 || !current.ok ||
            (i > 0 && current.value <= preview.value))
        {
            setItemColor(current.item, ::ui::theme::kError);
            if(i > 0) setItemColor(preview.item, ::ui::theme::kError);
            ok = false;
            break;
        }

        if(!range.at(i).IsRange(current.value))
            setItemColor(current.item, ::ui::theme::kWarning);
        else
            setItemColor(current.item, ::ui::theme::kNormal);
    }

    if(ok)
    {
        mySettings->CarbonMonoxideGasMix1 = items->at(0).value;
        mySettings->CarbonMonoxideGasMix2 = items->at(1).value;
    }
    table->blockSignals(false);
    return ok;
}

bool MainWindow::verifyMethaneTable()
{
    auto table = ui->methaneTableWidget;
    table->blockSignals(true);
    bool ok = true;
    auto items = getTableItems<numeric::fixed>(table);

    typedef numeric::fixed fixed;
    std::array<Range<fixed>, 3> range = {
        Range<fixed>(MethaneGasMix1Min, MethaneGasMix1Max),
        Range<fixed>(MethaneGasMix2Min, MethaneGasMix2Max),
        Range<fixed>(MethaneGasMix3Min, MethaneGasMix3Max),
    };

    // Проверка возрастающей последовательности
    for(int i = 0; i < (int)items->size(); i++){
        auto& current = items->at(i);
        auto& preview = items->at(i ? i - 1 : i);

        if(current.value < 0 || !current.ok ||
                (i > 0 && current.value <= preview.value))
        {
            setItemColor(current.item, ::ui::theme::kError);
            if(i > 0) setItemColor(preview.item, ::ui::theme::kError);
            ok = false;
            break;
        }

        if(!range.at(i).IsRange(current.value))
            setItemColor(current.item, ::ui::theme::kWarning);
        else
            setItemColor(current.item, ::ui::theme::kNormal);
    }

    if(ok)
    {
        mySettings->MethaneGasMix1 = items->at(0).value;
        mySettings->MethaneGasMix2 = items->at(1).value;
        mySettings->MethaneGasMix3 = items->at(2).value;
    }
    table->blockSignals(false);
    return ok;
}

void MainWindow::setEnabledGasMixButtons(int gasMix, bool enable)
{    
    switch(gasMix)
    {
        case GasMixTable::GasMix1:
            setEnabledLayout(ui->GasMix1ButtonsLayout, enable);
            ui->GMALL1->setEnabled(enable);
            break;
        case GasMixTable::GasMix2:
            setEnabledLayout(ui->GasMix2ButtonsLayout, enable);
            break;
        case GasMixTable::GasMix3:
            setEnabledLayout(ui->GasMix3ButtonsLayout, enable);
            break;
    }
}

void MainWindow::setVisibleLayout(QLayout* layout, bool visible)
{
    for (int i = 0; i < layout->count(); i++)
    {
        QWidget* w = nullptr;
        if((w = layout->itemAt(i)->widget()) != nullptr)
            w->setVisible(visible);
    }
}

void MainWindow::setEnabledLayout(QLayout* layout, bool enable)
{
    for (int i = 0; i < layout->count(); i++)
    {
        QWidget* w = nullptr;
        if((w = layout->itemAt(i)->widget()) != nullptr)
            w->setEnabled(enable);
    }
}

void MainWindow::setEnabledGasMixButton(int index, int gasMix, bool enable)
{
    QWidget* w = nullptr;
    switch(gasMix)
    {
        case GasMixTable::GasMix1:
            w = ui->GasMix1ButtonsLayout->itemAt(index)->widget();
            break;
        case GasMixTable::GasMix2:
            w = ui->GasMix2ButtonsLayout->itemAt(index)->widget();
            break;
        case GasMixTable::GasMix3:
            w = ui->GasMix3ButtonsLayout->itemAt(index)->widget();
            break;
    }
    if(w != nullptr)
        w->setEnabled(enable);
}

float MainWindow::getGasMixTableItem(int type, int indexColumn)
{
    float result = 0;
    switch(type)
    {
    case GasType::Methane:
        result = ui->methaneTableWidget->item(0, indexColumn)->text().toFloat();
    case GasType::CarbonMonoxide:
        result = ui->carbonMonoxideTableWidget->item(0, indexColumn)->text().toFloat();
    }
    return result;
}

void MainWindow::clearRow(QTableWidget* table, int row)
{
    for(int i = 0; i < table->columnCount(); i++)
        table->item(row, i)->setText("");
}

void MainWindow::setRowColor(QTableWidget* table, int row, QColor color)
{
    for(int i = 0; i < table->columnCount(); i++)
        table->item(row, i)->setBackground(color);
}

void MainWindow::rowsColorRedraw(QTableWidget* table)
{
    table->blockSignals(true);
    for(int j = 0; j < table->rowCount(); j++)
    {
        if(j == workflow.pollIndex && !excluded.contains(workflow.pollIndex))
        {
            setRowColor(table, workflow.pollIndex, ::ui::theme::kRequest);
        }
        else
        {
            auto color = excluded.contains(j) ? ::ui::theme::kDisabled : ::ui::theme::kNormal;
            setRowColor(table, j, color);
        }
    }
    table->blockSignals(false);
}

void MainWindow::settingsButton()
{
    SettingsWindow* _settings = new SettingsWindow(this);
    _settings->setAttribute(Qt::WA_DeleteOnClose);
    _settings->show();
}

void MainWindow::startButton()
{    
    if (ui->actionStart->isChecked())
    {
        if (deviceBackend->OpenPort(mySettings->PortName))
        {
            ui->actionStart->setToolTip("Остановить");
            for (auto& sgitem : sgitemArr)
            {
                sgitem->OpenProtocol(nullptr, false);
                sgitem->SetLegacyFallbackEnabled(mySettings->LegacyProtocolEnabled);
            }

            workflow.currentMode = app::workflow::Mode::SendRequestData;
            ui->actionSettings->setEnabled(false);
            ui->actionLicenseKey->setEnabled(false);
            currPort->setText(mySettings->PortName);

            ui->settAddrLabel->setText("Сетевой адрес прибора, который в данный момент настраивается:");
            ui->sysAddrLabel->setText("Сетевой адрес прибора, который в данный момент настраивается:");
            ui->addrSpinBox1->setValue(0);
            ui->addrSpinBox1->setMaximum(247);
            ui->addrSpinBox1->setMinimum(0);
            ui->addrSpinBox4->setValue(0);
            ui->addrSpinBox4->setMaximum(247);
            ui->addrSpinBox4->setMinimum(0);
            ui->addrSpinBox2->setValue(1);
            ui->addrSpinBox3->setValue(1);
            ui->addrSpinBox5->setValue(0);
            ui->addrSpinBox5->setMaximum(247);
            ui->tabWidget->setCurrentIndex(Tabs::settingsTab);
            ui->tabWidget->setVisible(true);
            setVisibleLayout(ui->workSpinBoxLayout, true);
            setVisibleLayout(ui->calibSpinBoxLayout, true);
        }
        else
        {
            ui->actionStart->setChecked(false);
            queryStatus->setText("Ошибка открытия порта");
            QMessageBox::critical(this, nullptr, "Ошибка открытия порта", QMessageBox::Ok);
        }
    }
    else
    {  
        ui->actionStart->setToolTip("Запустить");
        for (auto& sgitem : sgitemArr)
            sgitem->CloseProtocol();

        ui->actionResetDevices->setVisible(false);
        ui->tabWidget->setVisible(false);
        ui->actionSettings->setEnabled(true);
        ui->actionLicenseKey->setEnabled(true);
        currPort->clear();
        queryStatus->clear();
        setResponseNA();
        currProtocol->setText("Протокол: UNKNOWN");
        deviceBackend->ClosePort();
    }
}


void MainWindow::timerOverflow1()
{    
    if(!deviceBackend->IsPortOpen()) return;
    if(ui->tabWidget->currentIndex() != Tabs::settingsTab) return;

    int addr = activate.IsRegistered() ? ui->addrSpinBox1->value() : 0;
    int index = 6;
    handleSettingsTabFlow(index, addr);
}

void MainWindow::handleSettingsTabFlow(int index, int addr)
{
    if(workflow.currentMode == app::workflow::Mode::WriteSettings)
    {
        sgitemArr.at(index)->Connect(addr);
        workflow.currentMode = app::workflow::Mode::WriteSettings2;
    }
    else if(workflow.currentMode == app::workflow::Mode::WriteSettings2)
    {
        if(sgitemArr.at(index)->GetState().Connected)
        {
            sgitemArr.at(index)->GetData();
            workflow.currentMode = app::workflow::Mode::WriteData;
        }
        else
        {
            verifyData(false);
            workflow.currentMode = app::workflow::Mode::SendRequestData;
        }
    }
    else if(!sgitemArr.at(index)->GetState().Connected)
    {
        sgitemArr.at(index)->Connect(addr);
        queryStatus->setText("Подключение к датчику " + QString::number(addr));
        setResponseNA();
    }
    else if(workflow.currentMode == app::workflow::Mode::WriteData)
    {
        if(sgitemArr.at(index)->GetState().Connected)
        {
            sgitemArr.at(index)->SetPrimarySettings(newSettings);
            workflow.currentMode = app::workflow::Mode::WaitWriteOk;
        }
        else
        {
            verifyData(false);
            workflow.currentMode = app::workflow::Mode::SendRequestData;
        }
    }
    else if(workflow.currentMode == app::workflow::Mode::WaitResponse)
    {
        const auto state = sgitemArr.at(index)->GetState();
        if (state.Bisy)
            return;

        if(state.NoError)
            setResponseOk();
        else
            setResponseNoReply();
        updateProtocolStatus(index);
        queryStatus->clear();
        workflow.currentMode = app::workflow::Mode::SendRequestData;
    }
    else if(workflow.currentMode == app::workflow::Mode::WaitWriteOk)
    {
        const auto state = sgitemArr.at(index)->GetState();
        if (state.Bisy)
            return;

        if(state.NoError)
            verifyData(true);
        else
            verifyData(false);
        workflow.currentMode = app::workflow::Mode::SendRequestData;
    }
    else if(workflow.currentMode == app::workflow::Mode::SendRequestData)
    {
        sgitemArr.at(index)->GetData();
        workflow.currentMode = app::workflow::Mode::WaitResponse;
        queryStatus->setText("Запрос отправлен к датчику " + QString::number(addr));
        setResponseNA();
    }
}

void MainWindow::timerOverflow2()
{
    if(!deviceBackend->IsPortOpen()) return;
    int tabIndex = ui->tabWidget->currentIndex();
    if(tabIndex != Tabs::workModeTab && tabIndex != Tabs::calibrationTab) return;
    int addr = ui->addrSpinBox3->value();
    auto* table = tabIndex == Tabs::workModeTab ? ui->workModeTableWidget : ui->calibrationTableWidget;

    if(workflow.currentMode == app::workflow::Mode::WaitConnect)
    {
        const auto state = sgitemArr.at(workflow.pollIndex)->GetState();
        if (state.Bisy)
            return;

        if(!state.Connected)
        {
            if(!excluded.contains(workflow.pollIndex))
            {
                clearRow(table, workflow.pollIndex);
                table->item(workflow.pollIndex, 0)->setText("ОБРЫВ");
            }
            workflow.advancePollIndex(excluded);

            workflow.currentMode = app::workflow::Mode::NOP;
        }
        else
        {
            workflow.currentMode = app::workflow::Mode::SendRequestData;
        }
    }

    if(workflow.currentMode == app::workflow::Mode::NOP)
    {
        workflow.currentMode = app::workflow::Mode::SendRequestData;
    }
    else if(workflow.currentMode == app::workflow::Mode::SendRequestData)
    {
        if(excluded.count() == 6)
        {
            queryStatus->clear();
            setResponseNA();
            currProtocol->setText("Протокол: N/A");
        }
        else
        {
            if(excluded.contains(workflow.pollIndex))
                workflow.advancePollIndex(excluded);

            rowsColorRedraw(table);
            if(!sgitemArr.at(workflow.pollIndex)->GetState().Connected)
            {
                sgitemArr.at(workflow.pollIndex)->Connect(addr + workflow.pollIndex);
                queryStatus->setText("Подключение к датчику " + QString::number(addr + workflow.pollIndex));
                setResponseNA();
                workflow.currentMode = app::workflow::Mode::WaitConnect;
            }
            else
            {
                sgitemArr.at(workflow.pollIndex)->GetData();
                workflow.currentMode = app::workflow::Mode::WaitResponse;
                queryStatus->setText("Запрос отправлен к датчику " + QString::number(addr + workflow.pollIndex));
                setResponseNA();
            }
        }
    }
    else if(workflow.currentMode == app::workflow::Mode::WaitResponse)
    {
        if(!excluded.contains(workflow.pollIndex))
         {
             const auto state = sgitemArr.at(workflow.pollIndex)->GetState();
             if (state.Bisy)
                 return;

             if(state.NoError)
             {
                 auto buff = sgitemArr.at(workflow.pollIndex)->Result();

                 if(buff != nullptr)
                 {
                     appendTrendSample(addr + workflow.pollIndex, *buff);

                     QString str;
                     if (buff->Type.SensorType == FLAG_CO_TYPE)
                         str = "CO";
                     else if(buff->Type.SensorType == FLAG_CH4_TYPE)
                         str = "CH4";
                     else
                         str = "N/A";

                     app::core::Journal& j = app::core::Journal::Instance();
                     j.U(buff->Snum, buff->U, buff->C);

                     table->item(workflow.pollIndex,0)->setText(str);
                     table->item(workflow.pollIndex,1)->setText(QString::number(buff->Snum));
                     table->item(workflow.pollIndex,2)->setText(QString::fromStdString(buff->U));
                     table->item(workflow.pollIndex,3)->setText(QString::fromStdString(buff->C));

                     if(tabIndex == Tabs::workModeTab)
                     {
                         int8_t realtemp = buff->T;
                         if (buff->Type.SensorType == FLAG_CH4_TYPE)
                            table->item(workflow.pollIndex,4)->setText(QString::number(realtemp));
                         else
                            table->item(workflow.pollIndex,4)->setText("-");

                         if(buff->iFlags.Overlaod)
                            table->item(workflow.pollIndex,5)->setText("Пр.");
                         else if(buff->iFlags.Thresold2)
                            table->item(workflow.pollIndex,5)->setText("П II");
                         else if(buff->iFlags.Thresold1)
                            table->item(workflow.pollIndex,5)->setText("П I");
                         else
                            table->item(workflow.pollIndex,5)->setText("");

                         if(buff->iFlags.TempThresold1)
                            table->item(workflow.pollIndex,6)->setText("ТП I");
                         else if(buff->iFlags.TempThresold2)
                            table->item(workflow.pollIndex,6)->setText("ТП II");
                         else
                            table->item(workflow.pollIndex,6)->setText("");
                     }

                    table->verticalHeaderItem(workflow.pollIndex)->setText(QString::number(buff->Nnum));
                    const auto protocol = sgitemArr.at(workflow.pollIndex)->Protocol();
                    if (protocol == device::ActiveProtocol::Legacy)
                        setRowColor(table, workflow.pollIndex, QColor(255, 244, 163));
                    setResponseOk();
                 }
                 else
                 {
                     clearRow(table, workflow.pollIndex);
                     table->item(workflow.pollIndex, 0)->setText("ОБРЫВ");
                     table->verticalHeaderItem(workflow.pollIndex)->setText("");
                     setResponseNoReply();
                 }
             }
             else
             {
                 clearRow(table, workflow.pollIndex);
                 table->item(workflow.pollIndex, 0)->setText("ОБРЫВ");
                 table->verticalHeaderItem(workflow.pollIndex)->setText("");

                 setResponseNoReply();

             }
             updateProtocolStatus(workflow.pollIndex);
             if(tabIndex == Tabs::calibrationTab)
                 gasMixRadionButtons();
             queryStatus->clear();
          }
          workflow.currentMode = app::workflow::Mode::SendRequestData;
          workflow.advancePollIndex(excluded);
    }
    else if(workflow.currentMode == app::workflow::Mode::ResetDevice)
    {
        sgitemArr.at(workflow.deviceAddr - addr)->ResetDevice();
        dataSent("Сброс датчика " + QString::number(workflow.deviceAddr), true);
        emit endDataSending();
        workflow.currentMode = app::workflow::Mode::NOP;
        workflow.pollIndex = 0;
    }
    else if(workflow.currentMode == app::workflow::Mode::WriteTempData)
    {
        handleWriteTempDataMode(addr);
    }
    else if(workflow.currentMode == app::workflow::Mode::ResetCalibration)
    {
        setResponseNA();
        queryStatus->setText("Сброс градуировки датчика " + QString::number(workflow.deviceAddr));
        sgitemArr.at(workflow.deviceAddr)->ResetCalibration();
        workflow.currentMode = app::workflow::Mode::WaitWriteOk;
    }
    else if(workflow.currentMode == app::workflow::Mode::WaitWriteOk)
    {
        const auto state = sgitemArr.at(workflow.deviceAddr)->GetState();
        if (state.Bisy)
            return;

        if(state.NoError)
            verifyData(true);
        else
            verifyData(false);
        workflow.currentMode = app::workflow::Mode::SendRequestData;
        workflow.pollIndex = 0;
    }
    else if(workflow.currentMode == app::workflow::Mode::WriteCalib)
    {
        handleWriteCalibMode();
    }
    else if(workflow.currentMode == app::workflow::Mode::WriteCalibAll)
    {
        handleWriteCalibAllMode(addr);
    }
    else if(workflow.currentMode == app::workflow::Mode::ResetAllDevices)
    {
        workflow.currentMode = app::workflow::Mode::SendRequestData;

        deviceBackend->ResetDeviceBroadcast();
        for (auto& sgitem : sgitemArr)
            sgitem->Disconnect();
        dataSent("Сброс всех датчиков", true);
        emit endDataSending();
     }
}

void MainWindow::timerOverflow3()
{
    if(!deviceBackend->IsPortOpen()) return;
    if(ui->tabWidget->currentIndex() != Tabs::systemInfoTab) return;
    int addr = ui->addrSpinBox4->value();
    auto table = ui->systemInfoTableWidget;
    int index = 6;


    if (workflow.currentMode == app::workflow::Mode::WaitWriteOk)
    {
        const auto state = sgitemArr.at(index)->GetState();
        if (state.Bisy)
            return;

        if(state.Connected)
            verifyData(true);
        else
            verifyData(false);
        workflow.currentMode = app::workflow::Mode::SendRequestData;
    }
    else if(!sgitemArr.at(index)->GetState().Connected)
    {
        sgitemArr.at(index)->Connect(addr);
        clearSystemInfoTable(table);
        queryStatus->setText("Подключение к датчику " + QString::number(addr));
        setResponseNA();
    }
    else if(workflow.currentMode == app::workflow::Mode::ResetDevice)
    {
        sgitemArr.at(workflow.deviceAddr)->ResetDevice();
        dataSent("Сброс датчика " + QString::number(workflow.deviceAddr), true);
        emit endDataSending();
        workflow.currentMode = app::workflow::Mode::SendRequestData;
    }
    else if(workflow.currentMode == app::workflow::Mode::WaitResponse)
    {
        const auto state = sgitemArr.at(index)->GetState();
        if (state.Bisy)
            return;

        if(state.NoError)
        {
            auto data = sgitemArr.at(index)->Result();
            if(data == nullptr)
            {
                clearSystemInfoTable(table);
                setResponseNoReply();
            }
            else
            {
                populateSystemInfoTable(table, *data, sgitemArr.at(index)->Capabilities());
                setResponseOk();
            }
        }
        else
        {
            setResponseNoReply();
            clearSystemInfoTable(table);

        }
        updateProtocolStatus(index);
        queryStatus->clear();
        workflow.currentMode = app::workflow::Mode::SendRequestData;
    }
    else if(workflow.currentMode == app::workflow::Mode::SendRequestData)
    {
        sgitemArr.at(index)->GetData();
        workflow.currentMode = app::workflow::Mode::WaitResponse;
        queryStatus->setText("Запрос отправлен к датчику " + QString::number(addr));
        setResponseNA();
    }
    else
    {
        if(sgitemArr.at(index)->GetState().Connected)
        {
            if(workflow.currentMode == app::workflow::Mode::ResetCounters)
            {
                sgitemArr.at(index)->ResetCounters();
                workflow.currentMode = app::workflow::Mode::WaitWriteOk;
            }
            else if(workflow.currentMode == app::workflow::Mode::ResetTempData)
            {
                sgitemArr.at(index)->ResetTempCorr();
                workflow.currentMode = app::workflow::Mode::WaitWriteOk;
            }
            else if(workflow.currentMode == app::workflow::Mode::ResetCalibration)
            {
                sgitemArr.at(index)->ResetCalibration();
                workflow.currentMode = app::workflow::Mode::WaitWriteOk;
            }
            else
            {
                verifyData(false);
                workflow.currentMode = app::workflow::Mode::SendRequestData;
            }
        }
        else
        {
            verifyData(false);
            workflow.currentMode = app::workflow::Mode::SendRequestData;
        }
    }
}

void MainWindow::clearSystemInfoTable(QTableWidget* table)
{
    for (int i = 0; i < table->rowCount(); i++)
        table->item(i, 0)->setText("");
}

void MainWindow::populateSystemInfoTable(QTableWidget* table, const domain::SgitemData& data, const device::DeviceCapabilities& caps)
{
    const bool hasExtendedInfo = caps.supportsExtendedSystemInfo;
    const bool hasTempComp = caps.supportsTempCompWrite;
    const bool hasTempThresholds = caps.supportsTempThresholds;
    QString str;

    table->item(0,0)->setText(QString::fromStdString(data.PGS0.toString(4)));
    table->item(1,0)->setText(QString::fromStdString(data.uPGS0.toString(4)));
    table->item(2,0)->setText(QString::fromStdString(data.PGS1.toString(4)));
    table->item(3,0)->setText(QString::fromStdString(data.uPGS1.toString(4)));
    table->item(4,0)->setText(QString::fromStdString(data.PGS2.toString(4)));
    table->item(5,0)->setText(QString::fromStdString(data.uPGS2.toString(4)));
    table->item(6,0)->setText(QString::fromStdString(data.A1.toString(4)));
    table->item(7,0)->setText(QString::fromStdString(data.B1.toString(4)));
    table->item(8,0)->setText(QString::fromStdString(data.A2.toString(4)));
    table->item(9,0)->setText(QString::fromStdString(data.B2.toString(4)));

    QString f = "орг.: %1, тип: %2";
    QString inf1, inf2, inf3;

    if (!hasExtendedInfo)
    {
        inf1 = "N/A";
        inf2 = "N/A";
        inf3 = "N/A";
    }
    else
    {
        if(data.ID0.raw() == 0 && data.D0.raw() == 0)
        {
            inf1 = "Нет данных";
        }
        else
        {
            inf1 = f.arg(data.ID0.OrgID)
                    .arg(data.ID0.Type);

            if(data.D0.raw() !=0)
            {
                QDate date(data.D0.Year + 2020, data.D0.Month, data.D0.Day);
                inf1 += ", дата: " + date.toString("dd.MM.yyyy");
            }
        }

        if(data.ID1.raw() == 0 && data.D1.raw() == 0)
        {
            inf2 = "Нет данных";
        }
        else
        {
            inf2 = f.arg(data.ID1.OrgID)
                    .arg(data.ID1.Type);

            if(data.D1.raw() !=0)
            {
                QDate date(data.D1.Year + 2020, data.D1.Month, data.D1.Day);
                inf2 += ", дата: " + date.toString("dd.MM.yyyy");
            }
        }

        if(data.ID2.raw() == 0 && data.D2.raw() == 0)
        {
            inf3 = "Нет данных";
        }
        else
        {
            inf3 = f.arg(data.ID2.OrgID)
                    .arg(data.ID2.Type);

            if(data.D2.raw() !=0)
            {
                QDate date(data.D2.Year + 2020, data.D2.Month, data.D2.Day);
                inf3 += ", дата: " + date.toString("dd.MM.yyyy");
            }
        }
    }

    table->item(10,0)->setText(inf1);
    table->item(11,0)->setText(inf2);
    table->item(12,0)->setText(inf3);

    str = QString::number(data.Livecnt) + " (";
    unsigned int d = data.Livecnt/24;
    unsigned int y = d/365;
    if (d != 0)
    {
        str += QString::number(d);
        if(d % 10 == 1 && d % 100 != 11)
          str += " день ";
        else if (d % 10 >= 2 && d % 10 <= 4 && (d % 100 < 10 || d % 100 >= 20))
          str += " дня";
        else
          str += " дней";
        if(y>0)
        {
            str += "; >" + QString::number(y);
            if(y == 1)
              str += " года";
            else
              str += " лет";
        }
    }
    str += ")";
    table->item(13,0)->setText(str);

    table->item(14,0)->setText(QString::number(data.P1cnt));
    table->item(15,0)->setText(QString::number(data.P2cnt));
    table->item(16,0)->setText(QString::number(data.Prcnt));
    table->item(17,0)->setText(QString::number(data.tP1cnt));
    table->item(18,0)->setText(hasTempThresholds ? QString::number(data.tP2cnt) : "N/A");

    str = QString::number(data.iFlags.raw());

    if(data.iFlags.raw() == 0)
        str.append(" (всё в норме)");
    else
    {
        QStringList list;

        if(data.iFlags.EndOfLife)
            list.append("конец жизни");
        else
        {
            if(data.iFlags.SensorBroken)
                list.append("обрыв сенсора");
            else if(data.iFlags.Overlaod)
                list.append("перегрузка");
            else if(data.iFlags.Thresold2)
                list.append("2 порог");
            else if(data.iFlags.Thresold1)
                list.append("1 порог");

            if(data.iFlags.EEPROMErr)
                list.append("ошибка EEPROM");


            if(data.iFlags.ValveBroken)
                list.append("обрыв клапана");
            else
            {
                if(data.iFlags.ValveOpen)
                    list.append("клапан открыт");
                if(data.iFlags.VavlveClosed)
                    list.append("клапан закрыт");
            }

            if(data.iFlags.TempErr)
                list.append("ошибка температуры");
            else if(data.iFlags.TempThresold2)
                list.append("2 темп. порог");
            else if(data.iFlags.TempThresold1)
                list.append("1 темп. порог");
        }
        str.append(" (" + list.join(", ") + ")");
    }

    table->item(19,0)->setText(str);
    table->item(20,0)->setText(QString::number(data.rT));
    table->item(21,0)->setText(QString::number(data.dT));
    table->item(22,0)->setText(hasTempComp ? QString::fromStdString(data.tcC0.toString(4)) : "N/A");
    table->item(23,0)->setText(hasTempComp ? QString::fromStdString(data.tcC1.toString(4)) : "N/A");
    table->item(24,0)->setText(hasTempComp ? QString::fromStdString(data.tcC2.toString(4)) : "N/A");
    table->item(25,0)->setText(hasTempComp ? QString::fromStdString(data.tcC3.toString(4)) : "N/A");
    table->item(26,0)->setText(hasTempComp ? QString::number(data.tcT0) : "N/A");
    table->item(27,0)->setText(hasTempComp ? QString::number(data.tcT1) : "N/A");
    table->item(28,0)->setText(hasTempComp ? QString::number(data.tcT2) : "N/A");
}

void MainWindow::timerOverflow4()
{
    if(!deviceBackend->IsPortOpen()) return;
    if(ui->tabWidget->currentIndex() != Tabs::tempCompTab) return;
    int addr = ui->addrSpinBox5->value();
    auto table = ui->systemInfoTableWidget;
    int index = 6;
    handleTempCompTabFlow(index, addr, table);
}

void MainWindow::handleTempCompTabFlow(int index, int addr, QTableWidget* table)
{
    if(workflow.currentMode == app::workflow::Mode::WriteSettings)
    {
        sgitemArr.at(index)->Connect(addr);
        workflow.currentMode = app::workflow::Mode::WriteSettings2;
    }
    else if(workflow.currentMode == app::workflow::Mode::WriteSettings2)
    {
        if(sgitemArr.at(index)->GetState().Connected)
        {
            sgitemArr.at(index)->GetData();
            workflow.currentMode = app::workflow::Mode::WriteData;
        }
        else
        {
            verifyData(false);
            workflow.currentMode = app::workflow::Mode::SendRequestData;
        }
    }
    else if(!sgitemArr.at(index)->GetState().Connected)
    {
        sgitemArr.at(index)->Connect(addr);
        clearSystemInfoTable(table);
        queryStatus->setText("Подключение к датчику " + QString::number(addr));
        setResponseNA();
    }
    else if(workflow.currentMode == app::workflow::Mode::WriteData)
    {
        if(sgitemArr.at(index)->GetState().Connected &&
           sgitemArr.at(index)->GetGasType() == FLAG_CH4_TYPE)
        {
            sgitemArr.at(index)->SetTempComp(newTCompSettings);
            workflow.currentMode = app::workflow::Mode::WaitWriteOk;
        }
        else
        {
            verifyData(false);
            workflow.currentMode = app::workflow::Mode::SendRequestData;
        }
    }
    else if(workflow.currentMode == app::workflow::Mode::WaitWriteOk)
    {
        const auto state = sgitemArr.at(index)->GetState();
        if (state.Bisy)
            return;

        if(state.NoError)
            verifyData(true);
        else
            verifyData(false);
        workflow.currentMode = app::workflow::Mode::SendRequestData;
    }
    else if(workflow.currentMode == app::workflow::Mode::WaitResponse)
    {
        const auto state = sgitemArr.at(index)->GetState();
        if (state.Bisy)
            return;

        if(state.NoError)
            setResponseOk();
        else
            setResponseNoReply();
        updateProtocolStatus(index);
        queryStatus->clear();
        workflow.currentMode = app::workflow::Mode::SendRequestData;
    }
    else if(workflow.currentMode == app::workflow::Mode::SendRequestData)
    {
        sgitemArr.at(index)->GetData();
        workflow.currentMode = app::workflow::Mode::WaitResponse;
        queryStatus->setText("Запрос отправлен к датчику " + QString::number(addr));
        setResponseNA();
    }
}

void MainWindow::aboutButton()
{
    AboutWindow* _about = new AboutWindow(this);
    _about->show();
}

void MainWindow::licenseButton()
{
    if(activate.IsRegistered())
    {
        LicenseWindow* _license = new LicenseWindow(this);
        _license->show();
    }
    else
    {
        EnteringKeyCode* _license = new EnteringKeyCode(this);
        _license->show();
    }
}

MainWindow::~MainWindow()
{
    delete mySettings;
    mySettings = nullptr;
    delete ui;
}
} // namespace app::ui
