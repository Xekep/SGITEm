#include "app/ui/mainwindow.h"
#include "ui_mainwindow.h"
#include "app/ui/windowchrome.h"
#include "build_version.h"
#include <QMouseEvent>
#include <QFontMetrics>
#include <QStatusBar>
#include <QDialog>
#include <QVBoxLayout>
#include <algorithm>
#include <QSignalBlocker>

namespace app::ui
{
app::core::Settings* mySettings;
app::core::Activate& activate = app::core::Activate::Instance();
int currentGasMix = GasMixTable::GasMix1;

namespace
{
constexpr int kWorkDeviceCount = 15;
constexpr int kCalibrationDeviceCount = 7;
constexpr int kDedicatedDeviceSessionIndex = kWorkDeviceCount;
constexpr int kDeviceSessionCount = kDedicatedDeviceSessionIndex + 1;
constexpr int kPrimaryRowVersion = 0;
constexpr int kPrimaryRowAddress = 1;
constexpr int kPrimaryRowSerial = 2;
constexpr int kPrimaryRowThreshold1 = 3;
constexpr int kPrimaryRowThreshold2 = 4;
constexpr int kPrimaryRowOverload = 5;
constexpr int kPrimaryRowDeviceClass = 6;
constexpr int kPrimaryRowSensorType = 7;
constexpr int kPrimaryRowValveMode = 8;
constexpr int kPrimaryRowTempThreshold1 = 9;
constexpr int kPrimaryRowTempThreshold2 = 10;
constexpr int kPrimaryRowTCompTemp1 = 11;
constexpr int kPrimaryRowTCompTemp2 = 12;
constexpr int kPrimaryRowTCompTemp3 = 13;
constexpr int kPrimaryRowTCompCoeff1 = 14;
constexpr int kPrimaryRowTCompCoeff2 = 15;
constexpr int kPrimaryRowTCompCoeff3 = 16;
constexpr int kPrimaryRowTCompCoeff4 = 17;
constexpr int kPrimaryRowCount = 18;
constexpr int kDefaultTCompTemp1 = 13;
constexpr int kDefaultTCompTemp2 = 27;
constexpr int kDefaultTCompTemp3 = 40;
constexpr double kDefaultTCompCoeff1 = 1.0;
constexpr double kDefaultTCompCoeff2 = 0.915;
constexpr double kDefaultTCompCoeff3 = 0.9;
constexpr double kDefaultTCompCoeff4 = 1.075;
} // namespace

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    windowchrome::applyNoMaximizeButtons(this, true);

    deviceBackend = std::make_unique<device::DeviceBackend>();
    for (int i = 0; i < kDeviceSessionCount; i++)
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

    const QStringList systemInfoRows = {
        "Версия ПО",
        "Газовая смесь № 1",
        "Напряжение при ПГС 1",
        "Газовая смесь № 2",
        "Напряжение при ПГС 2",
        "Газовая смесь № 3",
        "Напряжение при ПГС 3",
        "Коэффициент А1",
        "Коэффициент B1",
        "Коэффициент A2",
        "Коэффициент B2",
        "Инф. о градуировке ПГС 1",
        "Инф. о градуировке ПГС 2",
        "Инф. о градуировке ПГС 3",
        "Счётчик жизни",
        "Счётчик первых порогов",
        "Счётчик вторых порогов",
        "Счётчик перегрузок",
        "Счётчик 1 темп. порога",
        "Счётчик 2 темп. порога",
        "Флаги устройства",
        "Измеренная температура",
        "Температурная поправка",
        "Термокомп. коэфф. 1",
        "Термокомп. коэфф. 2",
        "Термокомп. коэфф. 3",
        "Термокомп. коэфф. 4",
        "Термокомп. порог 1",
        "Термокомп. порог 2",
        "Термокомп. порог 3"
    };
    ui->systemInfoTableWidget->setRowCount(systemInfoRows.size());
    ui->systemInfoTableWidget->setVerticalHeaderLabels(systemInfoRows);
    for (int row = 0; row < ui->systemInfoTableWidget->rowCount(); ++row)
    {
        if (ui->systemInfoTableWidget->item(row, 0) == nullptr)
            ui->systemInfoTableWidget->setItem(row, 0, new QTableWidgetItem());
    }

    if (ui->calibrationTableWidget->columnCount() < 6)
    {
        ui->calibrationTableWidget->setColumnCount(6);
        ui->calibrationTableWidget->setHorizontalHeaderLabels(
            QStringList() << "Тип" << "Заводской N" << "Напряжение" << "Концентрация" << "Темп." << "Пороги");
    }

    auto ensureDeviceTableShape = [](QTableWidget* table, int rowCount) {
        if (table == nullptr)
            return;

        const int columnCount = table->columnCount();
        table->setRowCount(rowCount);
        for (int row = 0; row < rowCount; ++row)
        {
            if (table->verticalHeaderItem(row) == nullptr)
                table->setVerticalHeaderItem(row, new QTableWidgetItem(QString::number(row + 1)));
            for (int col = 0; col < columnCount; ++col)
            {
                auto* item = table->item(row, col);
                if (item == nullptr)
                {
                    item = new QTableWidgetItem();
                    table->setItem(row, col, item);
                }
                item->setTextAlignment(Qt::AlignCenter);
            }
        }
    };
    ensureDeviceTableShape(ui->workModeTableWidget, kWorkDeviceCount);
    ensureDeviceTableShape(ui->calibrationTableWidget, kCalibrationDeviceCount);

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
        table->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
    }
    applyTableTypography();
    ui->systemInfoTableWidget->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    auto alignColumnCenter = [](QTableWidget* table, int column) {
        for (int row = 0; row < table->rowCount(); ++row)
        {
            auto* item = table->item(row, column);
            if (item != nullptr)
                item->setTextAlignment(Qt::AlignCenter);
        }
    };
    alignColumnCenter(ui->workModeTableWidget, 0);
    alignColumnCenter(ui->workModeTableWidget, 1);
    alignColumnCenter(ui->workModeTableWidget, 2);
    alignColumnCenter(ui->workModeTableWidget, 3);
    alignColumnCenter(ui->workModeTableWidget, 4);
    alignColumnCenter(ui->workModeTableWidget, 5);
    alignColumnCenter(ui->workModeTableWidget, 6);
    alignColumnCenter(ui->calibrationTableWidget, 0);
    alignColumnCenter(ui->calibrationTableWidget, 1);
    alignColumnCenter(ui->calibrationTableWidget, 2);
    alignColumnCenter(ui->calibrationTableWidget, 3);
    alignColumnCenter(ui->calibrationTableWidget, 4);
    alignColumnCenter(ui->calibrationTableWidget, 5);

    const QString noSelectionVisual =
        "QTableWidget { selection-background-color: transparent; selection-color: palette(text); }"
        "QTableWidget::item:selected:active { background: transparent; color: palette(text); }"
        "QTableWidget::item:selected:!active { background: transparent; color: palette(text); }";
    ui->workModeTableWidget->setStyleSheet(noSelectionVisual);
    ui->calibrationTableWidget->setStyleSheet(noSelectionVisual);
    ui->systemInfoTableWidget->setStyleSheet(noSelectionVisual);

    ui->coeffcompTableWidget->horizontalHeaderItem(1)->setToolTip("Коэфф. компенсации при температуре ≥ Темп. 1");
    ui->coeffcompTableWidget->item(0, 1)->setToolTip("Коэфф. компенсации при температуре ≥ Темп. 1");
    ui->coeffcompTableWidget->horizontalHeaderItem(2)->setToolTip("Коэфф. компенсации при температуре ≥ Темп. 2");
    ui->coeffcompTableWidget->item(0, 2)->setToolTip("Коэфф. компенсации при температуре ≥ Темп. 2");
    ui->coeffcompTableWidget->horizontalHeaderItem(3)->setToolTip("Коэфф. компенсации при температуре ≥ Темп. 3");
    ui->coeffcompTableWidget->item(0, 3)->setToolTip("Коэфф. компенсации при температуре ≥ Темп. 3");
    ui->coeffcompTableWidget->horizontalHeaderItem(0)->setToolTip("Коэфф. компенсации при температуре < Темп. 1");
    ui->coeffcompTableWidget->item(0, 0)->setToolTip("Коэфф. компенсации при температуре < Темп. 1");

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
    ui->GMALL1->setStyleSheet(QString());
    ui->GMALL1->setProperty("gas_enabled", false);
    ui->calibrationTableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->calibrationTableWidget->setSelectionMode(QAbstractItemView::ExtendedSelection);
    connect(ui->calibrationTableWidget->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, [this]() { updateCalibrateSelectedActionState(); });
    syncExcludedRowInteractivity();
    updateCalibrateSelectedActionState();
    connect(this, &MainWindow::dataSent, this, &MainWindow::showActionResultToast);

    chart = new app::core::Chart(ui->plot);
    verifyTempCompTab();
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
    auto* item = table->itemAt(pos);
    if (item == nullptr)
        return;
    uint index = item->row();
    uint addr = kDedicatedDeviceSessionIndex;

    if(sgitemArr.at(addr)->GetState().Connected)
    {
        QMenu *menu=new QMenu(this);
        int mode;
        QString actionTitle = "Обнулить ";
        if(activate.GetKeyInfo("calibration"))
        {
            bool canResetCategory = false;
            if(index >= 1 && index <= 13)
            {
                actionTitle += "градуировку";
                mode = app::workflow::Mode::ResetCalibration;
                canResetCategory = true;
            }
            else if(index >= 14 && index <= 19)
            {
                actionTitle += "счетчики";
                mode = app::workflow::Mode::ResetCounters;
                canResetCategory = true;
            }
            else if(index == 22)
            {
                actionTitle += "темп. поправку";
                mode = app::workflow::Mode::ResetTempData;
                canResetCategory = true;
            }
            if(canResetCategory)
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
    auto* item = table->itemAt(pos);
    if (item == nullptr)
        return;
    uint index = item->row();
    if (index >= static_cast<uint>(sgitemArr.size()))
        return;
    uint addr = index + ui->addrSpinBox3->value();

    if(!sgitemArr.at(index)->GetState().Connected) return;

    auto buff = sgitemArr.at(index)->Result();

    if(!excluded.contains(index) && buff != nullptr)
    {
        uint SN = buff->Snum;
        QMenu *menu=new QMenu(this);

        QAction* title = new QAction("Прибор № " + QString::number(SN), this);
        QAction* action1 = new QAction("Показать журналы", this);
        QAction* action2 = new QAction("Системная информация", this);
        QAction* action3 = new QAction("Сброс", this);
        title->setEnabled(false);
        menu->addAction(title);
        menu->addSeparator();
        menu->addAction(action1);
        menu->addAction(action2);
        menu->addAction(action3);
        connect(action1, &QAction::triggered, [this, SN] { openJournalMenu(SN); });
        connect(action2, &QAction::triggered, [this, index] { openSystemInfoWindowForRow(static_cast<int>(index)); });
        connect(action3, &QAction::triggered, [this, addr] { resetDeviceMenu(addr); });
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
    if (index >= static_cast<uint>(sgitemArr.size()))
        return;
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
        QAction* action3 = new QAction("Системная информация", this);
        QAction* action4 = new QAction("Сброс", this);
        int pgsNumber = 1;
        if (currentGasMix == GasMixTable::GasMix2)
            pgsNumber = 2;
        else if (currentGasMix == GasMixTable::GasMix3)
            pgsNumber = 3;

        QAction* action5 = new QAction(QString("Градуировать ПГС %1").arg(pgsNumber), this);
        title->setEnabled(false);
        menu->addAction(title);
        menu->addSeparator();
        menu->addAction(action5);
        menu->addAction(action1);
        menu->addAction(action2);
        menu->addAction(action3);
        menu->addAction(action4);
        connect(action5, &QAction::triggered, this, &MainWindow::calibrateAll);
        connect(action1, &QAction::triggered, [this, SN] { openJournalMenu(SN); });
        connect(action2, &QAction::triggered, [this, index] { resetCalibrationMenu(index); });
        connect(action3, &QAction::triggered, [this, index] { openSystemInfoWindowForRow(static_cast<int>(index)); });
        connect(action4, &QAction::triggered, [this, addr] { resetDeviceMenu(addr); });
        menu->popup(table->viewport()->mapToGlobal(pos));
    }
}


void MainWindow::initUI()
{
    ui->tabWidget->setVisible(false);

    ui->toolBar->toggleViewAction()->setEnabled(false);
    ui->statusBar->setSizeGripEnabled(false);
    this->setWindowTitle(QString("Настройка и градуировка СГИТЭм - [Версия %1.%2.%3 Сборка %4]")
                         .arg(VERSION_MAJOR)
                         .arg(VERSION_MINOR)
                         .arg(VERSION_MICRO)
                         .arg(VERSION_BUILD));

    queryStatus = new QLabel();
    queryStatus->setMinimumWidth(220);
    responseStatus = new QLabel();
    responseStatus->setMinimumWidth(85);
    currPort = new QLabel();
    currPort->setMinimumWidth(80);
    currProtocol = new QLabel();
    currProtocol->setMinimumWidth(130);
    QWidget * widget = new QWidget();
    QHBoxLayout* layout = new QHBoxLayout(widget);
    layout->setContentsMargins(4, 0, 4, 0);
    layout->setSpacing(8);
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
    if (ui->calibrationTableWidget->columnCount() >= 6)
    {
        ui->calibrationTableWidget->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
        ui->calibrationTableWidget->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
        ui->calibrationTableWidget->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
        ui->calibrationTableWidget->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
        ui->calibrationTableWidget->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
    }
    setupWorkModeTabLayout();
    setupPrimarySettingsTabLayout();
    setupCalibrationTabLayout();
    setupTempCompTabLayout();
    setupSystemInfoTabLayout();
    const QSize fixedMainSize(900, 640);
    resize(fixedMainSize);
    setMinimumSize(fixedMainSize);
    setMaximumSize(fixedMainSize);
}

void MainWindow::setupWorkModeTabLayout()
{
    if (ui->workModeTab == nullptr || ui->workModeTab->layout() != nullptr)
        return;

    auto* tabLayout = new QVBoxLayout(ui->workModeTab);
    tabLayout->setContentsMargins(8, 8, 8, 8);
    tabLayout->setSpacing(6);

    auto* workGroup = new QGroupBox("Рабочий режим", ui->workModeTab);
    auto* workGroupLayout = new QVBoxLayout(workGroup);
    workGroupLayout->setContentsMargins(8, 8, 8, 8);
    workGroupLayout->setSpacing(6);

    auto* topRow = new QWidget(workGroup);
    auto* topLayout = new QHBoxLayout(topRow);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(8);
    topLayout->addWidget(ui->layoutWidget_15, 1);

    // Work tab uses context menu operations; extra button is removed from visual flow.
    ui->layoutWidget_16->setVisible(false);

    workGroupLayout->addWidget(topRow, 0);
    workGroupLayout->addWidget(ui->workModeTableWidget, 1);
    tabLayout->addWidget(workGroup, 1);
}

void MainWindow::setupPrimarySettingsTabLayout()
{
    if (ui->primarySettingsTab == nullptr || ui->primarySettingsTab->layout() != nullptr)
        return;

    auto* tabLayout = new QVBoxLayout(ui->primarySettingsTab);
    tabLayout->setContentsMargins(8, 8, 8, 8);
    tabLayout->setSpacing(6);

    auto* primaryGroup = new QGroupBox("Первичные настройки", ui->primarySettingsTab);
    auto* primaryGroupLayout = new QVBoxLayout(primaryGroup);
    primaryGroupLayout->setContentsMargins(8, 8, 8, 8);
    primaryGroupLayout->setSpacing(6);

    auto* topRowWidget = new QWidget(primaryGroup);
    auto* topRowLayout = new QHBoxLayout(topRowWidget);
    topRowLayout->setContentsMargins(0, 0, 0, 0);
    topRowLayout->setSpacing(6);

    topRowLayout->addWidget(ui->layoutWidget_7, 1);
    ui->layoutWidget_6->setVisible(false);
    ui->plusButton->setVisible(false);
    ui->minusButton->setVisible(false);

    primaryGroupLayout->addWidget(topRowWidget, 0);
    buildPrimarySettingsUnifiedTable();
    primaryGroupLayout->addWidget(primarySettingsUnifiedTable, 1);
    primaryGroupLayout->addWidget(ui->layoutWidget_9, 0);

    tabLayout->addWidget(primaryGroup, 1);
    tabLayout->addWidget(ui->layoutWidget_8, 0);

    ui->mainTableWidget->setVisible(false);
    ui->thresoldTableWidget->setVisible(false);
    ui->tempthresoldTableWidget->setVisible(false);
    ui->layoutWidget_2->setVisible(false);

    ui->layoutWidget_8->setMinimumHeight(0);
    ui->readSettingsButton->setMinimumHeight(0);
    ui->writeSettingsButton->setMinimumHeight(0);
    ui->defaultLifeButton->setMinimumHeight(0);
    ui->horizontalLayout_4->setContentsMargins(0, 0, 0, 0);
    ui->horizontalLayout_4->setSpacing(4);
    ui->horizontalLayout_9->setContentsMargins(0, 0, 0, 0);
    ui->horizontalLayout_9->setSpacing(4);

    syncPrimarySettingsUnifiedFromLegacy();
}

void MainWindow::buildPrimarySettingsUnifiedTable()
{
    if (primarySettingsUnifiedTable != nullptr)
        return;

    primarySettingsUnifiedTable = new QTableWidget(kPrimaryRowCount, 2, ui->primarySettingsTab);
    primarySettingsUnifiedTable->setObjectName("primarySettingsUnifiedTable");
    primarySettingsUnifiedTable->setStyleSheet(
        "QTableWidget { selection-background-color: transparent; selection-color: palette(text); }"
        "QTableWidget::item:selected:active { background: transparent; color: palette(text); }"
        "QTableWidget::item:selected:!active { background: transparent; color: palette(text); }");
    primarySettingsUnifiedTable->setAlternatingRowColors(true);
    primarySettingsUnifiedTable->verticalHeader()->setVisible(false);
    primarySettingsUnifiedTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    primarySettingsUnifiedTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    primarySettingsUnifiedTable->setColumnWidth(1, 190);
    primarySettingsUnifiedTable->setEditTriggers(QAbstractItemView::AllEditTriggers);
    primarySettingsUnifiedTable->setSelectionMode(QAbstractItemView::SingleSelection);
    primarySettingsUnifiedTable->setSelectionBehavior(QAbstractItemView::SelectItems);
    primarySettingsUnifiedTable->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    primarySettingsUnifiedTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    primarySettingsUnifiedTable->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    primarySettingsUnifiedTable->verticalHeader()->setDefaultSectionSize(29);
    primarySettingsUnifiedTable->setHorizontalHeaderLabels(QStringList() << "Параметр" << "Значение");

    const QStringList labels = {
        "Версия ПО",
        "Сетевой номер",
        "Заводской номер",
        "Порог 1",
        "Порог 2",
        "Перегрузка",
        "Класс прибора",
        "Тип прибора",
        "Работа с клапаном",
        "Темп. порог 1",
        "Темп. порог 2",
        "ТК темп. 1",
        "ТК темп. 2",
        "ТК темп. 3",
        "ТК коэфф. 1",
        "ТК коэфф. 2",
        "ТК коэфф. 3",
        "ТК коэфф. 4"
    };

    for (int row = 0; row < labels.size(); ++row)
    {
        auto* nameItem = new QTableWidgetItem(labels[row]);
        nameItem->setFlags((nameItem->flags() | Qt::ItemIsEnabled) & ~Qt::ItemIsEditable);
        nameItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        primarySettingsUnifiedTable->setItem(row, 0, nameItem);

        auto* valueItem = new QTableWidgetItem();
        valueItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        primarySettingsUnifiedTable->setItem(row, 1, valueItem);
    }

    auto* versionNameItem = primarySettingsUnifiedTable->item(kPrimaryRowVersion, 0);
    auto* versionValueItem = primarySettingsUnifiedTable->item(kPrimaryRowVersion, 1);
    if (versionNameItem != nullptr)
    {
        versionNameItem->setForeground(QBrush(QColor(130, 130, 130)));
        versionNameItem->setFlags(versionNameItem->flags() & ~Qt::ItemIsSelectable);
    }
    if (versionValueItem != nullptr)
    {
        versionValueItem->setForeground(QBrush(QColor(130, 130, 130)));
        versionValueItem->setBackground(QBrush(QColor(240, 240, 240)));
        versionValueItem->setFlags(versionValueItem->flags() & ~(Qt::ItemIsEditable | Qt::ItemIsSelectable | Qt::ItemIsEnabled));
    }

    primaryAddrSpin = new QSpinBox(primarySettingsUnifiedTable);
    primaryAddrSpin->setRange(0, 247);
    primaryAddrSpin->setButtonSymbols(QAbstractSpinBox::UpDownArrows);
    primaryAddrSpin->setAlignment(Qt::AlignRight);
    primaryAddrSpin->setFrame(false);
    primaryAddrSpin->setKeyboardTracking(false);
    primaryAddrSpin->setMinimumWidth(170);
    primarySettingsUnifiedTable->setCellWidget(kPrimaryRowAddress, 1, primaryAddrSpin);
    primaryAddrSpinLastValue = primaryAddrSpin->value();
    connect(primaryAddrSpin, &QSpinBox::valueChanged, this, [this](int value) {
        if (primarySettingsSyncInProgress || primarySettingsUnifiedTable == nullptr)
            return;

        const int delta = value - primaryAddrSpinLastValue;
        primaryAddrSpinLastValue = value;
        if (!primarySpinPairSyncInProgress && (delta == 1 || delta == -1) && primarySerialSpin != nullptr)
        {
            primarySpinPairSyncInProgress = true;
            const int serialValue = primarySerialSpin->value();
            const int bounded = std::clamp(serialValue + delta, primarySerialSpin->minimum(), primarySerialSpin->maximum());
            primarySerialSpin->setValue(bounded);
            primarySpinPairSyncInProgress = false;
        }

        auto* item = primarySettingsUnifiedTable->item(kPrimaryRowAddress, 1);
        if (item != nullptr)
            item->setText(QString::number(value));
        syncPrimarySettingsLegacyFromUnified(kPrimaryRowAddress);
        setttingsTabChanged();
    });

    primarySerialSpin = new QSpinBox(primarySettingsUnifiedTable);
    primarySerialSpin->setRange(0, 65535);
    primarySerialSpin->setButtonSymbols(QAbstractSpinBox::UpDownArrows);
    primarySerialSpin->setAlignment(Qt::AlignRight);
    primarySerialSpin->setFrame(false);
    primarySerialSpin->setKeyboardTracking(false);
    primarySerialSpin->setMinimumWidth(170);
    primarySettingsUnifiedTable->setCellWidget(kPrimaryRowSerial, 1, primarySerialSpin);
    primarySerialSpinLastValue = primarySerialSpin->value();
    connect(primarySerialSpin, &QSpinBox::valueChanged, this, [this](int value) {
        if (primarySettingsSyncInProgress || primarySettingsUnifiedTable == nullptr)
            return;

        const int delta = value - primarySerialSpinLastValue;
        primarySerialSpinLastValue = value;
        if (!primarySpinPairSyncInProgress && (delta == 1 || delta == -1) && primaryAddrSpin != nullptr)
        {
            primarySpinPairSyncInProgress = true;
            const int addrValue = primaryAddrSpin->value();
            const int bounded = std::clamp(addrValue + delta, primaryAddrSpin->minimum(), primaryAddrSpin->maximum());
            primaryAddrSpin->setValue(bounded);
            primarySpinPairSyncInProgress = false;
        }

        auto* item = primarySettingsUnifiedTable->item(kPrimaryRowSerial, 1);
        if (item != nullptr)
            item->setText(QString::number(value));
        syncPrimarySettingsLegacyFromUnified(kPrimaryRowSerial);
        setttingsTabChanged();
    });

    primaryClassCombo = new QComboBox(primarySettingsUnifiedTable);
    primaryClassCombo->addItem("Бытовой");
    primaryClassCombo->addItem("Промышленный");
    primaryClassCombo->setMinimumWidth(170);
    primarySettingsUnifiedTable->setCellWidget(kPrimaryRowDeviceClass, 1, primaryClassCombo);
    connect(primaryClassCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (primarySettingsSyncInProgress)
            return;
        if (index == 0)
            ui->domesticRadioButton->setChecked(true);
        else
            ui->industrialRadioButton->setChecked(true);
        setttingsTabChanged();
    });

    primarySensorCombo = new QComboBox(primarySettingsUnifiedTable);
    primarySensorCombo->addItem("CH4");
    primarySensorCombo->addItem("CO");
    primarySensorCombo->setItemData(0, QBrush(::ui::theme::kSensorTypeCH4), Qt::BackgroundRole);
    primarySensorCombo->setItemData(1, QBrush(::ui::theme::kSensorTypeCO), Qt::BackgroundRole);
    primarySensorCombo->setMinimumWidth(170);
    primarySettingsUnifiedTable->setCellWidget(kPrimaryRowSensorType, 1, primarySensorCombo);
    connect(primarySensorCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (primarySettingsSyncInProgress)
            return;
        if (index == 0)
            ui->methaneRadioButton->setChecked(true);
        else
            ui->carbonMonoxideRadioButton->setChecked(true);
        applyPrimarySensorVisuals();
        typeGasDetector();
        setttingsTabChanged();
    });

    primaryValveCombo = new QComboBox(primarySettingsUnifiedTable);
    primaryValveCombo->addItem("С клапаном");
    primaryValveCombo->addItem("Без клапана");
    primaryValveCombo->setMinimumWidth(170);
    primarySettingsUnifiedTable->setCellWidget(kPrimaryRowValveMode, 1, primaryValveCombo);
    connect(primaryValveCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (primarySettingsSyncInProgress)
            return;
        if (index == 0)
            ui->valveRadioButton->setChecked(true);
        else
            ui->noValveRadioButton->setChecked(true);
        setttingsTabChanged();
    });

    connect(primarySettingsUnifiedTable, &QTableWidget::cellDoubleClicked, this, [this](int row, int column) {
        Q_UNUSED(column)
        if (primarySettingsUnifiedTable == nullptr || primarySettingsSyncInProgress || primarySettingsUnifiedTable->isRowHidden(row))
            return;

        auto cycleCombo = [](QComboBox* combo) {
            if (combo == nullptr || combo->count() < 2)
                return;
            combo->setCurrentIndex((combo->currentIndex() + 1) % combo->count());
        };

        if (row == kPrimaryRowDeviceClass)
            cycleCombo(primaryClassCombo);
        else if (row == kPrimaryRowSensorType)
            cycleCombo(primarySensorCombo);
        else if (row == kPrimaryRowValveMode)
            cycleCombo(primaryValveCombo);
    });

    connect(primarySettingsUnifiedTable, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* item) {
        if (item == nullptr || primarySettingsSyncInProgress || item->column() != 1)
            return;
        if (item->row() <= kPrimaryRowSerial)
            return;
        if (item->row() >= kPrimaryRowDeviceClass && item->row() <= kPrimaryRowValveMode)
            return;
        syncPrimarySettingsLegacyFromUnified(item->row());
        setttingsTabChanged();
    });

    primarySettingsUnifiedTable->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(primarySettingsUnifiedTable, &QTableWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        if (primarySettingsUnifiedTable == nullptr)
            return;

        auto* item = primarySettingsUnifiedTable->itemAt(pos);
        if (item == nullptr)
            return;

        const int row = item->row();
        if (row < kPrimaryRowTCompTemp1 || row > kPrimaryRowTCompCoeff4 || primarySettingsUnifiedTable->isRowHidden(row))
            return;

        QMenu menu(primarySettingsUnifiedTable);
        QAction* showChartAction = menu.addAction("Показать график ТК");
        QAction* selectedAction = menu.exec(primarySettingsUnifiedTable->viewport()->mapToGlobal(pos));
        if (selectedAction == showChartAction)
            showTempCompChartFromContext();
    });

    const auto syncFromLegacy = [this](QTableWidgetItem*) {
        syncPrimarySettingsUnifiedFromLegacy();
    };
    connect(ui->mainTableWidget, &QTableWidget::itemChanged, this, syncFromLegacy);
    connect(ui->thresoldTableWidget, &QTableWidget::itemChanged, this, syncFromLegacy);
    connect(ui->tempthresoldTableWidget, &QTableWidget::itemChanged, this, syncFromLegacy);
    connect(ui->tempcompTableWidget, &QTableWidget::itemChanged, this, syncFromLegacy);
    connect(ui->coeffcompTableWidget, &QTableWidget::itemChanged, this, syncFromLegacy);

    primarySettingsUnifiedTable->setMinimumHeight(380);
}

void MainWindow::applyPrimarySensorVisuals()
{
    if (primarySettingsUnifiedTable == nullptr || primarySensorCombo == nullptr)
        return;

    const bool methaneSelected = (primarySensorCombo->currentIndex() == 0);
    const QColor currentColor = methaneSelected ? ::ui::theme::kSensorTypeCH4 : ::ui::theme::kSensorTypeCO;
    primarySensorCombo->setStyleSheet(QString("QComboBox { background-color: %1; }").arg(currentColor.name()));

    primarySensorCombo->setItemData(0, QBrush(::ui::theme::kSensorTypeCH4), Qt::BackgroundRole);
    primarySensorCombo->setItemData(1, QBrush(::ui::theme::kSensorTypeCO), Qt::BackgroundRole);

    auto* sensorValueItem = primarySettingsUnifiedTable->item(kPrimaryRowSensorType, 1);
    if (sensorValueItem != nullptr)
        sensorValueItem->setBackground(QBrush(currentColor));
}

void MainWindow::syncPrimarySettingsUnifiedFromLegacy()
{
    if (primarySettingsUnifiedTable == nullptr)
        return;

    if (primarySettingsSyncInProgress)
        return;

    primarySettingsSyncInProgress = true;
    QSignalBlocker blocker(primarySettingsUnifiedTable);

    const auto getLegacyValue = [](QTableWidget* table, int row, int column) -> QString {
        if (table == nullptr)
            return {};
        auto* item = table->item(row, column);
        return item == nullptr ? QString() : item->text();
    };
    const auto getLegacyItem = [](QTableWidget* table, int row, int column) -> QTableWidgetItem* {
        if (table == nullptr)
            return nullptr;
        return table->item(row, column);
    };

    const QString versionText = ui->versionLabel->text().isEmpty() ? "n/a" : ui->versionLabel->text();
    primarySettingsUnifiedTable->item(kPrimaryRowVersion, 1)->setText(versionText);
    primarySettingsUnifiedTable->item(kPrimaryRowAddress, 1)->setText(getLegacyValue(ui->mainTableWidget, 0, 0));
    primarySettingsUnifiedTable->item(kPrimaryRowSerial, 1)->setText(getLegacyValue(ui->mainTableWidget, 0, 1));
    primarySettingsUnifiedTable->item(kPrimaryRowThreshold1, 1)->setText(getLegacyValue(ui->thresoldTableWidget, 0, 0));
    primarySettingsUnifiedTable->item(kPrimaryRowThreshold2, 1)->setText(getLegacyValue(ui->thresoldTableWidget, 0, 1));
    primarySettingsUnifiedTable->item(kPrimaryRowOverload, 1)->setText(getLegacyValue(ui->thresoldTableWidget, 0, 2));
    primarySettingsUnifiedTable->item(kPrimaryRowDeviceClass, 1)->setText(ui->domesticRadioButton->isChecked() ? "Бытовой" : "Промышленный");
    primarySettingsUnifiedTable->item(kPrimaryRowSensorType, 1)->setText(ui->methaneRadioButton->isChecked() ? "CH4" : "CO");
    primarySettingsUnifiedTable->item(kPrimaryRowValveMode, 1)->setText(ui->valveRadioButton->isChecked() ? "С клапаном" : "Без клапана");
    primarySettingsUnifiedTable->item(kPrimaryRowTempThreshold1, 1)->setText(getLegacyValue(ui->tempthresoldTableWidget, 0, 0));
    primarySettingsUnifiedTable->item(kPrimaryRowTempThreshold2, 1)->setText(getLegacyValue(ui->tempthresoldTableWidget, 0, 1));
    primarySettingsUnifiedTable->item(kPrimaryRowTCompTemp1, 1)->setText(getLegacyValue(ui->tempcompTableWidget, 0, 0));
    primarySettingsUnifiedTable->item(kPrimaryRowTCompTemp2, 1)->setText(getLegacyValue(ui->tempcompTableWidget, 0, 1));
    primarySettingsUnifiedTable->item(kPrimaryRowTCompTemp3, 1)->setText(getLegacyValue(ui->tempcompTableWidget, 0, 2));
    primarySettingsUnifiedTable->item(kPrimaryRowTCompCoeff1, 1)->setText(getLegacyValue(ui->coeffcompTableWidget, 0, 1));
    primarySettingsUnifiedTable->item(kPrimaryRowTCompCoeff2, 1)->setText(getLegacyValue(ui->coeffcompTableWidget, 0, 2));
    primarySettingsUnifiedTable->item(kPrimaryRowTCompCoeff3, 1)->setText(getLegacyValue(ui->coeffcompTableWidget, 0, 3));
    primarySettingsUnifiedTable->item(kPrimaryRowTCompCoeff4, 1)->setText(getLegacyValue(ui->coeffcompTableWidget, 0, 0));

    auto syncPrimaryColorFromLegacy = [&](int unifiedRow, QTableWidget* srcTable, int srcColumn) {
        auto* unifiedItem = primarySettingsUnifiedTable->item(unifiedRow, 1);
        auto* srcItem = getLegacyItem(srcTable, 0, srcColumn);
        if (unifiedItem != nullptr && srcItem != nullptr)
            unifiedItem->setBackground(srcItem->background());
    };
    syncPrimaryColorFromLegacy(kPrimaryRowTCompTemp1, ui->tempcompTableWidget, 0);
    syncPrimaryColorFromLegacy(kPrimaryRowTCompTemp2, ui->tempcompTableWidget, 1);
    syncPrimaryColorFromLegacy(kPrimaryRowTCompTemp3, ui->tempcompTableWidget, 2);
    syncPrimaryColorFromLegacy(kPrimaryRowTCompCoeff1, ui->coeffcompTableWidget, 1);
    syncPrimaryColorFromLegacy(kPrimaryRowTCompCoeff2, ui->coeffcompTableWidget, 2);
    syncPrimaryColorFromLegacy(kPrimaryRowTCompCoeff3, ui->coeffcompTableWidget, 3);
    syncPrimaryColorFromLegacy(kPrimaryRowTCompCoeff4, ui->coeffcompTableWidget, 0);

    bool okAddr = false;
    const int addrValue = primarySettingsUnifiedTable->item(kPrimaryRowAddress, 1)->text().toInt(&okAddr);
    bool okSN = false;
    const int snValue = primarySettingsUnifiedTable->item(kPrimaryRowSerial, 1)->text().toInt(&okSN);

    if (primaryAddrSpin != nullptr)
    {
        QSignalBlocker spinBlock(primaryAddrSpin);
        primaryAddrSpin->setValue(okAddr ? addrValue : 0);
        primaryAddrSpinLastValue = primaryAddrSpin->value();
    }
    if (primarySerialSpin != nullptr)
    {
        QSignalBlocker spinBlock(primarySerialSpin);
        primarySerialSpin->setValue(okSN ? snValue : 0);
        primarySerialSpinLastValue = primarySerialSpin->value();
    }
    if (primaryClassCombo != nullptr)
    {
        QSignalBlocker comboBlock(primaryClassCombo);
        primaryClassCombo->setCurrentIndex(ui->domesticRadioButton->isChecked() ? 0 : 1);
    }
    if (primarySensorCombo != nullptr)
    {
        QSignalBlocker comboBlock(primarySensorCombo);
        primarySensorCombo->setCurrentIndex(ui->methaneRadioButton->isChecked() ? 0 : 1);
    }
    if (primaryValveCombo != nullptr)
    {
        QSignalBlocker comboBlock(primaryValveCombo);
        primaryValveCombo->setCurrentIndex(ui->valveRadioButton->isChecked() ? 0 : 1);
    }

    const bool hasSN = activate.GetKeyInfo("sn");
    const bool hasThresholds = activate.GetKeyInfo("thresolds");
    const bool hasTempThresholds = activate.GetKeyInfo("tthresolds");
    const bool hasTempComp = activate.GetKeyInfo("tcomp");
    const bool hasDeviceClass = activate.GetKeyInfo("deviceclass");
    const bool hasSensorType = activate.GetKeyInfo("sensortype");
    const bool methaneSensor = ui->methaneRadioButton->isChecked();

    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowSerial, !hasSN);
    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowThreshold1, !hasThresholds);
    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowThreshold2, !hasThresholds);
    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowOverload, !hasThresholds);
    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTempThreshold1, !hasTempThresholds || !methaneSensor);
    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTempThreshold2, !hasTempThresholds || !methaneSensor);
    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowDeviceClass, !hasDeviceClass);
    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowSensorType, !hasSensorType);
    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowValveMode, false);
    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTCompTemp1, !hasTempComp || !methaneSensor);
    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTCompTemp2, !hasTempComp || !methaneSensor);
    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTCompTemp3, !hasTempComp || !methaneSensor);
    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTCompCoeff1, !hasTempComp || !methaneSensor);
    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTCompCoeff2, !hasTempComp || !methaneSensor);
    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTCompCoeff3, !hasTempComp || !methaneSensor);
    primarySettingsUnifiedTable->setRowHidden(kPrimaryRowTCompCoeff4, !hasTempComp || !methaneSensor);

    applyPrimarySensorVisuals();

    primarySettingsSyncInProgress = false;
}

void MainWindow::syncPrimarySettingsLegacyFromUnified(int row)
{
    if (primarySettingsUnifiedTable == nullptr || row < 0 || row >= kPrimaryRowCount)
        return;

    auto* source = primarySettingsUnifiedTable->item(row, 1);
    if (source == nullptr)
        return;

    primarySettingsSyncInProgress = true;
    QSignalBlocker blockMain(ui->mainTableWidget);
    QSignalBlocker blockThreshold(ui->thresoldTableWidget);
    QSignalBlocker blockTemp(ui->tempthresoldTableWidget);
    QSignalBlocker blockTempComp(ui->tempcompTableWidget);
    QSignalBlocker blockCoeffComp(ui->coeffcompTableWidget);

    QString value = source->text();
    bool tempCompChanged = false;
    switch (row)
    {
    case kPrimaryRowVersion:
        // Version is read-only in unified table.
        break;
    case kPrimaryRowAddress:
        if (primaryAddrSpin != nullptr)
            value = QString::number(primaryAddrSpin->value());
        if (ui->mainTableWidget->item(0, 0) != nullptr)
            ui->mainTableWidget->item(0, 0)->setText(value);
        break;
    case kPrimaryRowSerial:
        if (primarySerialSpin != nullptr)
            value = QString::number(primarySerialSpin->value());
        if (ui->mainTableWidget->item(0, 1) != nullptr)
            ui->mainTableWidget->item(0, 1)->setText(value);
        break;
    case kPrimaryRowThreshold1:
        if (ui->thresoldTableWidget->item(0, 0) != nullptr)
            ui->thresoldTableWidget->item(0, 0)->setText(value);
        break;
    case kPrimaryRowThreshold2:
        if (ui->thresoldTableWidget->item(0, 1) != nullptr)
            ui->thresoldTableWidget->item(0, 1)->setText(value);
        break;
    case kPrimaryRowOverload:
        if (ui->thresoldTableWidget->item(0, 2) != nullptr)
            ui->thresoldTableWidget->item(0, 2)->setText(value);
        break;
    case kPrimaryRowTempThreshold1:
        if (ui->tempthresoldTableWidget->item(0, 0) != nullptr)
            ui->tempthresoldTableWidget->item(0, 0)->setText(value);
        break;
    case kPrimaryRowTempThreshold2:
        if (ui->tempthresoldTableWidget->item(0, 1) != nullptr)
            ui->tempthresoldTableWidget->item(0, 1)->setText(value);
        break;
    case kPrimaryRowTCompTemp1:
        if (ui->tempcompTableWidget->item(0, 0) != nullptr)
            ui->tempcompTableWidget->item(0, 0)->setText(value);
        tempCompChanged = true;
        break;
    case kPrimaryRowTCompTemp2:
        if (ui->tempcompTableWidget->item(0, 1) != nullptr)
            ui->tempcompTableWidget->item(0, 1)->setText(value);
        tempCompChanged = true;
        break;
    case kPrimaryRowTCompTemp3:
        if (ui->tempcompTableWidget->item(0, 2) != nullptr)
            ui->tempcompTableWidget->item(0, 2)->setText(value);
        tempCompChanged = true;
        break;
    case kPrimaryRowTCompCoeff1:
        if (ui->coeffcompTableWidget->item(0, 1) != nullptr)
            ui->coeffcompTableWidget->item(0, 1)->setText(value);
        tempCompChanged = true;
        break;
    case kPrimaryRowTCompCoeff2:
        if (ui->coeffcompTableWidget->item(0, 2) != nullptr)
            ui->coeffcompTableWidget->item(0, 2)->setText(value);
        tempCompChanged = true;
        break;
    case kPrimaryRowTCompCoeff3:
        if (ui->coeffcompTableWidget->item(0, 3) != nullptr)
            ui->coeffcompTableWidget->item(0, 3)->setText(value);
        tempCompChanged = true;
        break;
    case kPrimaryRowTCompCoeff4:
        if (ui->coeffcompTableWidget->item(0, 0) != nullptr)
            ui->coeffcompTableWidget->item(0, 0)->setText(value);
        tempCompChanged = true;
        break;
    case kPrimaryRowDeviceClass:
        if (primaryClassCombo != nullptr)
        {
            if (primaryClassCombo->currentIndex() == 0)
                ui->domesticRadioButton->setChecked(true);
            else
                ui->industrialRadioButton->setChecked(true);
        }
        break;
    case kPrimaryRowSensorType:
        if (primarySensorCombo != nullptr)
        {
            if (primarySensorCombo->currentIndex() == 0)
                ui->methaneRadioButton->setChecked(true);
            else
                ui->carbonMonoxideRadioButton->setChecked(true);
            typeGasDetector();
        }
        break;
    case kPrimaryRowValveMode:
        if (primaryValveCombo != nullptr)
        {
            if (primaryValveCombo->currentIndex() == 0)
                ui->valveRadioButton->setChecked(true);
            else
                ui->noValveRadioButton->setChecked(true);
        }
        break;
    default:
        break;
    }

    primarySettingsSyncInProgress = false;
    if (tempCompChanged)
    {
        verifyTempCompTab();
        syncPrimarySettingsUnifiedFromLegacy();
    }
}

void MainWindow::setupCalibrationTabLayout()
{
    if (ui->calibrationTab == nullptr || ui->calibrationTab->layout() != nullptr)
        return;

    auto* tabLayout = new QVBoxLayout(ui->calibrationTab);
    tabLayout->setContentsMargins(8, 8, 8, 8);
    tabLayout->setSpacing(6);

    auto* calibGroup = new QGroupBox("Градуировка", ui->calibrationTab);
    auto* calibGroupLayout = new QVBoxLayout(calibGroup);
    calibGroupLayout->setContentsMargins(8, 8, 8, 8);
    calibGroupLayout->setSpacing(6);

    auto* topRow = new QWidget(calibGroup);
    auto* topLayout = new QHBoxLayout(topRow);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(8);
    topLayout->addWidget(ui->layoutWidget_22, 1);

    auto* pgsPanel = new QWidget(topRow);
    auto* pgsLayout = new QVBoxLayout(pgsPanel);
    pgsLayout->setContentsMargins(0, 0, 0, 0);
    pgsLayout->setSpacing(2);
    pgsLayout->addWidget(ui->label_6, 0, Qt::AlignHCenter);
    pgsLayout->addWidget(ui->layoutWidget_21);

    currentGasMixLabel = new QLabel("Текущий ПГС: ПГС 1", pgsPanel);
    currentGasMixLabel->setAlignment(Qt::AlignHCenter);
    QFont currentGasMixFont = currentGasMixLabel->font();
    currentGasMixFont.setBold(true);
    currentGasMixLabel->setFont(currentGasMixFont);
    pgsLayout->addWidget(currentGasMixLabel);
    pgsLayout->addWidget(ui->GMALL1);
    topLayout->addWidget(pgsPanel, 0);
    calibGroupLayout->addWidget(topRow, 0);

    auto* dataRow = new QWidget(calibGroup);
    auto* dataLayout = new QHBoxLayout(dataRow);
    dataLayout->setContentsMargins(0, 0, 0, 0);
    dataLayout->setSpacing(8);
    dataLayout->addWidget(ui->calibrationTableWidget, 1);
    calibGroupLayout->addWidget(dataRow, 1);

    auto* mixRow = new QWidget(calibGroup);
    auto* mixLayout = new QHBoxLayout(mixRow);
    mixLayout->setContentsMargins(0, 0, 0, 0);
    mixLayout->setSpacing(8);

    auto configurePgsTableLayout = [](QGroupBox* group, QTableWidget* table) {
        if (group == nullptr || table == nullptr)
            return;

        table->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);

        if (group->layout() == nullptr)
        {
            auto* groupLayout = new QVBoxLayout(group);
            groupLayout->setContentsMargins(8, 8, 8, 8);
            groupLayout->setSpacing(0);
            groupLayout->addWidget(table, 1);
        }
    };
    configurePgsTableLayout(ui->groupBox_4, ui->methaneTableWidget);
    configurePgsTableLayout(ui->groupBox_5, ui->carbonMonoxideTableWidget);

    const int bottomGroupMinHeight = 120;
    ui->groupBox_4->setMinimumHeight(bottomGroupMinHeight);
    ui->groupBox_5->setMinimumHeight(bottomGroupMinHeight);
    ui->groupBox_6->setMinimumHeight(bottomGroupMinHeight);
    ui->groupBox_4->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    ui->groupBox_5->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    ui->groupBox_6->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    mixLayout->addWidget(ui->groupBox_4, 2);
    mixLayout->addWidget(ui->groupBox_5, 2);
    mixLayout->addWidget(ui->groupBox_6, 1);

    calibGroupLayout->addWidget(mixRow, 0);
    tabLayout->addWidget(calibGroup, 1);

    updateCurrentGasMixLabel(currentGasMix);
}

void MainWindow::setupSystemInfoTabLayout()
{
    if (ui->systemInfoTab == nullptr || ui->systemInfoTab->layout() != nullptr)
        return;

    auto* tabLayout = new QVBoxLayout(ui->systemInfoTab);
    tabLayout->setContentsMargins(8, 8, 8, 8);
    tabLayout->setSpacing(6);

    auto* sysGroup = new QGroupBox("Системная информация", ui->systemInfoTab);
    auto* sysGroupLayout = new QVBoxLayout(sysGroup);
    sysGroupLayout->setContentsMargins(8, 8, 8, 8);
    sysGroupLayout->setSpacing(6);
    sysGroupLayout->addWidget(ui->layoutWidget_1, 0);
    sysGroupLayout->addWidget(ui->systemInfoTableWidget, 1);
    tabLayout->addWidget(sysGroup, 1);
}

void MainWindow::setupTempCompTabLayout()
{
    if (ui->tempCompTab == nullptr || ui->tempCompTab->layout() != nullptr)
        return;

    auto* tabLayout = new QVBoxLayout(ui->tempCompTab);
    tabLayout->setContentsMargins(8, 8, 8, 8);
    tabLayout->setSpacing(6);

    auto* tcompGroup = new QGroupBox("Температурная компенсация", ui->tempCompTab);
    auto* tcompGroupLayout = new QVBoxLayout(tcompGroup);
    tcompGroupLayout->setContentsMargins(8, 8, 8, 8);
    tcompGroupLayout->setSpacing(6);

    tcompGroupLayout->addWidget(ui->layoutWidget_11, 0);

    ui->plot->setMinimumHeight(220);
    ui->plot->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    tcompGroupLayout->addWidget(ui->plot, 1);

    auto* bottomRow = new QWidget(tcompGroup);
    auto* bottomLayout = new QVBoxLayout(bottomRow);
    bottomLayout->setContentsMargins(0, 0, 0, 0);
    bottomLayout->setSpacing(8);

    auto* thresholdGroup = new QGroupBox("Пороги", bottomRow);
    thresholdGroup->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* thresholdLayout = new QVBoxLayout(thresholdGroup);
    thresholdLayout->setContentsMargins(8, 8, 8, 8);
    thresholdLayout->setSpacing(6);
    ui->tempcompTableWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ui->tempcompTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tempcompTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    thresholdLayout->addWidget(ui->tempcompTableWidget);

    auto* coeffGroup = new QGroupBox("Коэффициенты", bottomRow);
    coeffGroup->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* coeffLayout = new QVBoxLayout(coeffGroup);
    coeffLayout->setContentsMargins(8, 8, 8, 8);
    coeffLayout->setSpacing(6);
    ui->coeffcompTableWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ui->coeffcompTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->coeffcompTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    coeffLayout->addWidget(ui->coeffcompTableWidget);

    bottomLayout->addWidget(thresholdGroup, 1);
    bottomLayout->addWidget(coeffGroup, 1);
    tcompGroupLayout->addWidget(bottomRow, 1);
    tcompGroupLayout->addWidget(ui->layoutWidget_10, 0);
    tabLayout->addWidget(tcompGroup, 1);
}

void MainWindow::applyTableTypography()
{
    const std::array<QTableWidget*, 10> tables = {
        ui->mainTableWidget,
        ui->thresoldTableWidget,
        ui->tempthresoldTableWidget,
        ui->workModeTableWidget,
        ui->calibrationTableWidget,
        ui->systemInfoTableWidget,
        ui->tempcompTableWidget,
        ui->coeffcompTableWidget,
        ui->methaneTableWidget,
        ui->carbonMonoxideTableWidget
    };

    for (auto* table : tables)
    {
        if (table == nullptr)
            continue;

        QFont font = table->font();
        if (table == ui->workModeTableWidget || table == ui->calibrationTableWidget)
            font.setPointSize(std::max(font.pointSize(), 12));
        else
            font.setPointSize(std::max(font.pointSize(), 10));
        table->setFont(font);

        const int rowHeight = std::max(22, QFontMetrics(font).height() + 10);
        table->verticalHeader()->setDefaultSectionSize(rowHeight);
        table->verticalHeader()->setMinimumSectionSize(rowHeight);
    }

    auto normalizeDeviceTableVisuals = [](QTableWidget* table) {
        if (table == nullptr)
            return;

        const QFont tableFont = table->font();
        table->horizontalHeader()->setFont(tableFont);
        table->verticalHeader()->setFont(tableFont);
        table->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
        table->verticalHeader()->setDefaultAlignment(Qt::AlignCenter);

        for (int row = 0; row < table->rowCount(); ++row)
        {
            auto* vHeaderItem = table->verticalHeaderItem(row);
            if (vHeaderItem == nullptr)
            {
                vHeaderItem = new QTableWidgetItem(QString::number(row + 1));
                table->setVerticalHeaderItem(row, vHeaderItem);
            }
            vHeaderItem->setFont(tableFont);
            vHeaderItem->setTextAlignment(Qt::AlignCenter);

            for (int col = 0; col < table->columnCount(); ++col)
            {
                auto* item = table->item(row, col);
                if (item == nullptr)
                {
                    item = new QTableWidgetItem();
                    table->setItem(row, col, item);
                }
                item->setFont(tableFont);
                item->setTextAlignment(Qt::AlignCenter);
            }
        }
    };

    normalizeDeviceTableVisuals(ui->workModeTableWidget);
    normalizeDeviceTableVisuals(ui->calibrationTableWidget);

    const int sysRowHeight = std::max(20, QFontMetrics(ui->systemInfoTableWidget->font()).height() + 8);
    ui->systemInfoTableWidget->verticalHeader()->setDefaultSectionSize(sysRowHeight);
    ui->systemInfoTableWidget->verticalHeader()->setMinimumSectionSize(sysRowHeight);
}

void MainWindow::syncExcludedRowInteractivity()
{
    auto* sel = ui->calibrationTableWidget->selectionModel();
    if (sel != nullptr)
    {
        for (int row = 0; row < kCalibrationDeviceCount; ++row)
        {
            if (excluded.contains(row))
                sel->select(ui->calibrationTableWidget->model()->index(row, 0),
                            QItemSelectionModel::Deselect | QItemSelectionModel::Rows);
        }
    }

    for (int row = 0; row < kCalibrationDeviceCount; ++row)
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
    if (row < 0 || row >= kWorkDeviceCount)
        return;

    if (exclude)
    {
        if (!excluded.contains(row))
            excluded.append(row);
        if (row < ui->workModeTableWidget->rowCount())
        {
            clearRow(ui->workModeTableWidget, row);
            setRowColor(ui->workModeTableWidget, row, ::ui::theme::kDisabled);
        }
        if (row < ui->calibrationTableWidget->rowCount())
        {
            clearRow(ui->calibrationTableWidget, row);
            setRowColor(ui->calibrationTableWidget, row, ::ui::theme::kDisabled);
        }
    }
    else
    {
        excluded.removeAll(row);
        if (row < ui->workModeTableWidget->rowCount())
            setRowColor(ui->workModeTableWidget, row, ::ui::theme::kNormal);
        if (row < ui->calibrationTableWidget->rowCount())
            setRowColor(ui->calibrationTableWidget, row, ::ui::theme::kNormal);
    }
}

bool MainWindow::hasAnyPolledConnectedDevice()
{
    for (int row = 0; row < kCalibrationDeviceCount && row < static_cast<int>(sgitemArr.size()); ++row)
    {
        if (excluded.contains(row))
            continue;
        if (sgitemArr.at(row)->GetState().Connected)
            return true;
    }
    return false;
}

bool MainWindow::isCalibrationEligibleRow(int row)
{
    if (row < 0 || row >= kCalibrationDeviceCount || row >= static_cast<int>(sgitemArr.size()))
        return false;
    if (excluded.contains(row))
        return false;
    if (!sgitemArr.at(row)->GetState().Connected)
        return false;
    if (currentGasMix == GasMixTable::GasMix3 && sgitemArr.at(row)->GetGasType() == FLAG_CO_TYPE)
        return false;
    return true;
}

void MainWindow::refreshActionButtonsState()
{
    const bool hasConnectedPolled = hasAnyPolledConnectedDevice();
    ui->tempCorrButton->setEnabled(hasConnectedPolled);

    int eligibleSelectedCount = 0;
    const auto* selectionModel = ui->calibrationTableWidget->selectionModel();
    if (selectionModel != nullptr)
    {
        const auto rows = selectionModel->selectedRows();
        for (const QModelIndex& idx : rows)
        {
            if (isCalibrationEligibleRow(idx.row()))
                ++eligibleSelectedCount;
        }
    }

    const bool enabledByGas = ui->GMALL1->property("gas_enabled").toBool();
    const bool enabled = calibTableOk && enabledByGas && eligibleSelectedCount > 0;
    ui->GMALL1->setEnabled(enabled);

    if (!calibTableOk)
        ui->GMALL1->setToolTip("Проверьте значения ПГС в таблицах: есть ошибки ввода.");
    else if (!hasConnectedPolled)
        ui->GMALL1->setToolTip("Нет опрашиваемых датчиков для градуировки.");
    else if (eligibleSelectedCount == 0)
        ui->GMALL1->setToolTip("Выберите одну или несколько строк в таблице градуировки.");
}

void MainWindow::updateCalibrateSelectedActionState()
{
    refreshActionButtonsState();
}

void MainWindow::applySystemInfoGroupsStyle()
{
    // Strict style: no custom row coloring.
}

void MainWindow::setResponseOk()
{
    responseStatus->setText("ОК");
    responseStatus->setStyleSheet(QString());
    QFont f = responseStatus->font();
    f.setBold(true);
    responseStatus->setFont(f);
}

void MainWindow::setResponseNoReply()
{
    responseStatus->setText("ОБРЫВ");
    responseStatus->setStyleSheet(QString());
    QFont f = responseStatus->font();
    f.setBold(true);
    responseStatus->setFont(f);
}

void MainWindow::setResponseNA()
{
    responseStatus->setText("N/A");
    responseStatus->setStyleSheet(QString());
    QFont f = responseStatus->font();
    f.setBold(false);
    responseStatus->setFont(f);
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
    const int activeDeviceCount = ui->tabWidget->currentIndex() == Tabs::calibrationTab
        ? kCalibrationDeviceCount
        : kWorkDeviceCount;
    int excludedInActiveRange = 0;
    for (int i = 0; i < activeDeviceCount; ++i)
    {
        if (excluded.contains(i))
            ++excludedInActiveRange;
    }
    if (excludedInActiveRange == activeDeviceCount)
        return;
    workflow.currentMode = app::workflow::Mode::ResetAllDevices;
    progresswindow* _loading = new progresswindow("Сброс датчиков", 1,this);
    _loading->show();
}

void MainWindow::openTrendWindowForRow(int row)
{
    if (row < 0 || row >= kWorkDeviceCount)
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

void MainWindow::openSystemInfoWindowForRow(int row)
{
    if (row < 0 || row >= kWorkDeviceCount)
        return;

    const int baseAddr = ui->addrSpinBox3->value();
    const int absoluteAddr = baseAddr + row;
    auto window = systemInfoWindows.value(absoluteAddr);
    if (window == nullptr)
    {
        window = new app::ui::systeminfo::SystemInfoWindow(absoluteAddr, this);
        window->setAttribute(Qt::WA_DeleteOnClose);
        systemInfoWindows.insert(absoluteAddr, window);
        connect(window, &QObject::destroyed, this, [this, absoluteAddr]() {
            systemInfoWindows.remove(absoluteAddr);
        });
    }

    auto data = sgitemArr.at(row)->Result();
    if (data != nullptr)
    {
        updateOpenSystemInfoWindow(absoluteAddr, *data, sgitemArr.at(row)->Capabilities());
    }
    else
    {
        clearOpenSystemInfoWindow(absoluteAddr);
    }

    window->show();
    window->raise();
    window->activateWindow();
}

void MainWindow::updateOpenSystemInfoWindow(int absoluteAddr,
                                            const domain::SgitemData& data,
                                            const device::DeviceCapabilities& caps)
{
    auto window = systemInfoWindows.value(absoluteAddr);
    if (window == nullptr)
        return;

    auto* table = window->table();
    if (table == nullptr)
        return;

    populateSystemInfoTable(table, data, caps);
    window->setDeviceSerial(data.Snum);
}

void MainWindow::clearOpenSystemInfoWindow(int absoluteAddr)
{
    auto window = systemInfoWindows.value(absoluteAddr);
    if (window == nullptr)
        return;

    auto* table = window->table();
    if (table == nullptr)
        return;

    clearSystemInfoTable(table);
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

    if (excluded.contains(row))
        return;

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
    int excludedInCalibrationRange = 0;
    for (int i = 0; i < kCalibrationDeviceCount; ++i)
    {
        if (excluded.contains(i))
            ++excludedInCalibrationRange;
    }
    if (excludedInCalibrationRange != kCalibrationDeviceCount)
    {
        resetWriteTempState();
        workflow.currentMode = app::workflow::Mode::WriteTempData;
        progresswindow* _loading = new progresswindow(
            "Корректировка температуры",
            kCalibrationDeviceCount - excludedInCalibrationRange,
            this);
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
    int excludedInCalibrationRange = 0;
    for (int i = 0; i < kCalibrationDeviceCount; ++i)
    {
        if (excluded.contains(i))
            ++excludedInCalibrationRange;
    }

    if (excludedInCalibrationRange == kCalibrationDeviceCount)
    {
        resetWriteTempState();
        workflow.currentMode = app::workflow::Mode::SendRequestData;
        emit endDataSending();
        return;
    }

    if (state == 0)
    {
        while(index < kCalibrationDeviceCount && excluded.contains(index))
            ++index;

        if(index >= kCalibrationDeviceCount)
        {
            resetWriteTempState();
            workflow.currentMode = app::workflow::Mode::SendRequestData;
            workflow.pollIndex = 0;
            emit endDataSending();
            return;
        }

        while(index < kCalibrationDeviceCount)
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
    int excludedInCalibrationRange = 0;
    for (int i = 0; i < kCalibrationDeviceCount; ++i)
    {
        if (excluded.contains(i))
            ++excludedInCalibrationRange;
    }

    if(state == 0)
    {
        if(excludedInCalibrationRange == kCalibrationDeviceCount)
        {
            resetWriteCalibAllState();
            workflow.currentMode = app::workflow::Mode::SendRequestData;
            workflow.pollIndex = 0;
            emit endDataSending();
            return;
        }

        ++index;
        while(index < kCalibrationDeviceCount && excluded.contains(index))
            ++index;

        if(index >= kCalibrationDeviceCount)
        {
            resetWriteCalibAllState();
            workflow.currentMode = app::workflow::Mode::SendRequestData;
            workflow.pollIndex = 0;
            emit endDataSending();
            return;
        }

        while(index < kCalibrationDeviceCount)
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

    const int maxRowsForTab = (ui->tabWidget->currentIndex() == Tabs::calibrationTab)
        ? kCalibrationDeviceCount
        : kWorkDeviceCount;
    if (row < 0 || row >= maxRowsForTab)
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
            const int maxRowsForHeader = header == ui->calibrationTableWidget->verticalHeader()
                ? kCalibrationDeviceCount
                : kWorkDeviceCount;
            if (row >= 0 && row < maxRowsForHeader)
            {
                // Drop stale suppression state when a new explicit header click starts.
                suppressNextHeaderClick = false;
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
                const int maxRowsForHeader = header == ui->calibrationTableWidget->verticalHeader()
                    ? kCalibrationDeviceCount
                    : kWorkDeviceCount;
                if (row >= 0 && row < maxRowsForHeader)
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
        sgitemArr.at(kDedicatedDeviceSessionIndex)->Disconnect();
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
    refreshActionButtonsState();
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
    sgitemArr.at(kDedicatedDeviceSessionIndex)->Disconnect();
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
        if (row >= 0 && row < kCalibrationDeviceCount && !selectedRows.contains(row))
            selectedRows.append(row);
    }
    std::sort(selectedRows.begin(), selectedRows.end());
    if (selectedRows.isEmpty())
        return;

    excludedBackupForSelection = excluded;
    selectionCalibrationInProgress = true;
    excluded.clear();
    for (int i = 0; i < kCalibrationDeviceCount; ++i)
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
    if(!sgitemArr.at(kDedicatedDeviceSessionIndex)->GetState().Connected) return;
    auto buff = sgitemArr.at(kDedicatedDeviceSessionIndex)->Result();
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

        writeTempCompAfterPrimary = false;
        if (activate.GetKeyInfo("tcomp") &&
            ui->methaneRadioButton->isChecked() &&
            tempCompTableOk)
        {
            auto tempItems = getTableItems<int8_t>(ui->tempcompTableWidget);
            auto coeffItems = getTableItems<numeric::fixed>(ui->coeffcompTableWidget);

            newTCompSettings.temp1 = tempItems->at(0).value;
            newTCompSettings.temp2 = tempItems->at(1).value;
            newTCompSettings.temp3 = tempItems->at(2).value;

            newTCompSettings.tempC1 = coeffItems->at(1).value;
            newTCompSettings.tempC2 = coeffItems->at(2).value;
            newTCompSettings.tempC3 = coeffItems->at(3).value;
            newTCompSettings.tempC4 = coeffItems->at(0).value;
            writeTempCompAfterPrimary = true;
        }

        workflow.currentMode = app::workflow::Mode::WriteSettings;
    }
    else if(ui->tabWidget->currentIndex() == Tabs::tempCompTab)
    {
        writeTempCompAfterPrimary = false;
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
    int index = kDedicatedDeviceSessionIndex;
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

void MainWindow::showTempCompChartFromContext()
{
    if (!deviceBackend->IsPortOpen())
    {
        QMessageBox::information(this, nullptr, "Порт не открыт. Запустите опрос.");
        return;
    }

    const int index = kDedicatedDeviceSessionIndex;
    const auto state = sgitemArr.at(index)->GetState();
    auto buff = sgitemArr.at(index)->Result();
    if (!state.Connected || buff == nullptr)
    {
        QMessageBox::information(this, nullptr, "Нет данных для построения графика ТК. Сначала прочитайте настройки.");
        return;
    }

    const auto caps = sgitemArr.at(index)->Capabilities();
    const bool hasTempComp = caps.supportsTempCompWrite;
    const bool ch4 = buff->Type.SensorType == FLAG_CH4_TYPE;
    const bool noErr = buff->PGS0 != 0 && buff->PGS1 != 0;

    std::vector<app::core::points_arr> arr;
    if (hasTempComp && ch4 && noErr)
    {
        app::core::points_arr points;
        points.points << QPointF(-buff->B1 / buff->A1, 0);
        points.points << QPointF(buff->uPGS0, buff->PGS0);
        points.points << QPointF(buff->uPGS1, buff->PGS1);
        points.points << QPointF(buff->uPGS2, buff->PGS2);
        points.color = Qt::black;
        points.name = "CH4";
        arr.push_back(points);
    }
    else if (noErr)
    {
        app::core::points_arr points;
        points.points << QPointF(-buff->B1 / buff->A1, 0);
        points.points << QPointF(buff->uPGS0, buff->PGS0);
        points.points << QPointF(buff->uPGS1, buff->PGS1);
        points.color = Qt::black;
        points.name = "CO";
        arr.push_back(points);
    }

    if (arr.empty())
    {
        QMessageBox::information(this, nullptr, "Недостаточно данных для построения графика ТК.");
        return;
    }

    auto* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    windowchrome::applyNoMaximizeButtons(dialog, false);
    dialog->setWindowTitle("График ТК");
    dialog->resize(640, 420);

    auto* layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(0);

    auto* plotHost = new QWidget(dialog);
    layout->addWidget(plotHost, 1);

    auto* popupChart = new app::core::Chart(plotHost);
    popupChart->setParent(dialog);
    popupChart->Clear();
    for (const auto& points : arr)
        popupChart->AddLine(points);
    popupChart->SetToolTip(ch4 ? "Характеристика Метан" : "Характеристика Монооксид углерода");
    popupChart->SetVisible(true);

    dialog->show();
}

void MainWindow::readSettingsButton()
{
    int addr = ui->addrSpinBox1->value();
    int index = kDedicatedDeviceSessionIndex;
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

    int _currentGasMix = currentGasMix;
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

    for(int i = 0; i < kCalibrationDeviceCount; i++)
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
    updateCurrentGasMixLabel(gasMix);
    updateCalibrateSelectedActionState();
}

void MainWindow::updateCurrentGasMixLabel(int gasMix)
{
    if (currentGasMixLabel == nullptr)
        return;

    QString pgs = "ПГС 1";
    if (gasMix == GasMixTable::GasMix2)
        pgs = "ПГС 2";
    else if (gasMix == GasMixTable::GasMix3)
        pgs = "ПГС 3";

    currentGasMixLabel->setText("Текущий ПГС: " + pgs);
}

void MainWindow::showActionResultToast(const QString& text, bool success)
{
    if (responseStatus == nullptr)
        return;

    Q_UNUSED(success)
    ui->statusBar->showMessage(text, 2400);
    QToolTip::showText(mapToGlobal(rect().center()), text, this, rect(), 1400);
}

void MainWindow::typeGasDetector()
{
    auto ensureTableShape = [](QTableWidget* table, int rows, int columns, const QStringList& headers) {
        if (table == nullptr)
            return;

        if (table->rowCount() < rows)
            table->setRowCount(rows);
        if (table->columnCount() < columns)
            table->setColumnCount(columns);
        if (!headers.isEmpty() && headers.size() == table->columnCount())
            table->setHorizontalHeaderLabels(headers);

        for (int row = 0; row < rows; ++row)
        {
            for (int col = 0; col < columns; ++col)
            {
                auto* item = table->item(row, col);
                if (item == nullptr)
                {
                    item = new QTableWidgetItem();
                    table->setItem(row, col, item);
                }
                item->setTextAlignment(Qt::AlignCenter);
            }
        }
    };

    auto setText = [](QTableWidget* table, int row, int col, const QString& value) {
        if (table == nullptr)
            return;
        auto* item = table->item(row, col);
        if (item == nullptr)
        {
            item = new QTableWidgetItem();
            item->setTextAlignment(Qt::AlignCenter);
            table->setItem(row, col, item);
        }
        item->setText(value);
    };

    QSignalBlocker blockThreshold(ui->thresoldTableWidget);
    QSignalBlocker blockTempThreshold(ui->tempthresoldTableWidget);
    QSignalBlocker blockTemp(ui->tempcompTableWidget);
    QSignalBlocker blockCoeff(ui->coeffcompTableWidget);

    ensureTableShape(
        ui->tempcompTableWidget,
        1,
        3,
        QStringList() << "Температура 1" << "Температура 2" << "Температура 3");
    ensureTableShape(
        ui->coeffcompTableWidget,
        1,
        4,
        QStringList() << "Коэффициент 4" << "Коэффициент 1" << "Коэффициент 2" << "Коэффициент 3");

    if (ui->carbonMonoxideRadioButton->isChecked())
    {
        setText(ui->thresoldTableWidget, 0, ThresoldTable::Thresold1, QString::number(mySettings->CarbonMonoxideThresold1));
        setText(ui->thresoldTableWidget, 0, ThresoldTable::Thresold2, QString::number(mySettings->CarbonMonoxideThresold2));
        setText(ui->thresoldTableWidget, 0, ThresoldTable::Overload, QString::number(mySettings->CarbonMonoxideOverload));
        ui->tempthresoldTableWidget->setVisible(false);
    }
    else
    {
        setText(ui->thresoldTableWidget, 0, ThresoldTable::Thresold1, QString::number(mySettings->MethaneThresold1));
        setText(ui->thresoldTableWidget, 0, ThresoldTable::Thresold2, QString::number(mySettings->MethaneThresold2));
        setText(ui->thresoldTableWidget, 0, ThresoldTable::Overload, QString::number(mySettings->MethaneOverload));
        ui->tempthresoldTableWidget->setVisible(activate.GetKeyInfo("tthresolds"));
        setText(ui->tempthresoldTableWidget, 0, ThresoldTable::Thresold1, QString::number(40));
        setText(ui->tempthresoldTableWidget, 0, ThresoldTable::Thresold2, QString::number(70));

        setText(ui->tempcompTableWidget, 0, 0, QString::number(kDefaultTCompTemp1));
        setText(ui->tempcompTableWidget, 0, 1, QString::number(kDefaultTCompTemp2));
        setText(ui->tempcompTableWidget, 0, 2, QString::number(kDefaultTCompTemp3));

        // coeff column mapping: 1->C1, 2->C2, 3->C3, 0->C4
        setText(ui->coeffcompTableWidget, 0, 1, QString::number(kDefaultTCompCoeff1, 'f', 3));
        setText(ui->coeffcompTableWidget, 0, 2, QString::number(kDefaultTCompCoeff2, 'f', 3));
        setText(ui->coeffcompTableWidget, 0, 3, QString::number(kDefaultTCompCoeff3, 'f', 3));
        setText(ui->coeffcompTableWidget, 0, 0, QString::number(kDefaultTCompCoeff4, 'f', 3));

        if (primarySettingsUnifiedTable != nullptr)
        {
            auto setPrimary = [this](int row, const QString& value) {
                auto* item = primarySettingsUnifiedTable->item(row, 1);
                if (item != nullptr)
                    item->setText(value);
            };
            setPrimary(kPrimaryRowTCompTemp1, QString::number(kDefaultTCompTemp1));
            setPrimary(kPrimaryRowTCompTemp2, QString::number(kDefaultTCompTemp2));
            setPrimary(kPrimaryRowTCompTemp3, QString::number(kDefaultTCompTemp3));
            setPrimary(kPrimaryRowTCompCoeff1, QString::number(kDefaultTCompCoeff1, 'f', 3));
            setPrimary(kPrimaryRowTCompCoeff2, QString::number(kDefaultTCompCoeff2, 'f', 3));
            setPrimary(kPrimaryRowTCompCoeff3, QString::number(kDefaultTCompCoeff3, 'f', 3));
            setPrimary(kPrimaryRowTCompCoeff4, QString::number(kDefaultTCompCoeff4, 'f', 3));
        }
    }

    verifyTempCompTab();
    syncPrimarySettingsUnifiedFromLegacy();
    setttingsTabChanged();
}

void MainWindow::defaultButton()
{
    ui->lifeCounterSpinBox->setValue(::ui::theme::kDefaultLife);
}

void MainWindow::setThresoldTableItem(int indexColumn, const QString& value)
{
    ui->thresoldTableWidget->item(0, indexColumn)->setText(value);
    syncPrimarySettingsUnifiedFromLegacy();
}

void MainWindow::setTempThresoldTableItem(int indexColumn, int value)
{
    ui->tempthresoldTableWidget->item(0, indexColumn)->setText(QString::number(value));
    syncPrimarySettingsUnifiedFromLegacy();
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
    if(ui->methaneRadioButton->isChecked() && activate.GetKeyInfo("tcomp"))
    {
        verifyTempCompTab();
        ok &= tempCompTableOk;
    }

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
    tempCompTableOk = ok;
    ui->writeTCompSettingsButton->setEnabled(ok);

    if (primarySettingsUnifiedTable != nullptr)
    {
        auto syncPrimaryColorFromLegacy = [this](int unifiedRow, QTableWidget* srcTable, int srcColumn) {
            auto* unifiedItem = primarySettingsUnifiedTable->item(unifiedRow, 1);
            auto* srcItem = srcTable == nullptr ? nullptr : srcTable->item(0, srcColumn);
            if (unifiedItem != nullptr && srcItem != nullptr)
                unifiedItem->setBackground(srcItem->background());
        };

        syncPrimaryColorFromLegacy(kPrimaryRowTCompTemp1, ui->tempcompTableWidget, 0);
        syncPrimaryColorFromLegacy(kPrimaryRowTCompTemp2, ui->tempcompTableWidget, 1);
        syncPrimaryColorFromLegacy(kPrimaryRowTCompTemp3, ui->tempcompTableWidget, 2);
        syncPrimaryColorFromLegacy(kPrimaryRowTCompCoeff1, ui->coeffcompTableWidget, 1);
        syncPrimaryColorFromLegacy(kPrimaryRowTCompCoeff2, ui->coeffcompTableWidget, 2);
        syncPrimaryColorFromLegacy(kPrimaryRowTCompCoeff3, ui->coeffcompTableWidget, 3);
        syncPrimaryColorFromLegacy(kPrimaryRowTCompCoeff4, ui->coeffcompTableWidget, 0);
    }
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
    QLayoutItem* layoutItem = nullptr;
    switch(gasMix)
    {
        case GasMixTable::GasMix1:
            layoutItem = ui->GasMix1ButtonsLayout->itemAt(index);
            break;
        case GasMixTable::GasMix2:
            layoutItem = ui->GasMix2ButtonsLayout->itemAt(index);
            break;
        case GasMixTable::GasMix3:
            layoutItem = ui->GasMix3ButtonsLayout->itemAt(index);
            break;
    }
    if (layoutItem != nullptr)
        w = layoutItem->widget();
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
            const int maxPollBaseAddr = 247 - (kWorkDeviceCount - 1);
            ui->addrSpinBox2->setMaximum(maxPollBaseAddr);
            ui->addrSpinBox2->setMinimum(1);
            ui->addrSpinBox3->setMaximum(maxPollBaseAddr);
            ui->addrSpinBox3->setMinimum(1);
            ui->addrSpinBox2->setValue(1);
            ui->addrSpinBox3->setValue(1);
            ui->addrSpinBox5->setValue(0);
            ui->addrSpinBox5->setMaximum(247);
            ui->tabWidget->setCurrentIndex(Tabs::settingsTab);
            ui->tabWidget->setVisible(true);
            setVisibleLayout(ui->workSpinBoxLayout, true);
            setVisibleLayout(ui->calibSpinBoxLayout, true);
            refreshActionButtonsState();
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
        refreshActionButtonsState();
    }
}


void MainWindow::timerOverflow1()
{    
    if(!deviceBackend->IsPortOpen()) return;
    if(ui->tabWidget->currentIndex() != Tabs::settingsTab) return;

    int addr = activate.IsRegistered() ? ui->addrSpinBox1->value() : 0;
    int index = kDedicatedDeviceSessionIndex;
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
        {
            if (writeTempCompAfterPrimary)
            {
                const auto caps = sgitemArr.at(index)->Capabilities();
                auto data = sgitemArr.at(index)->Result();
                const bool canWriteTempComp = caps.supportsTempCompWrite &&
                                              data != nullptr &&
                                              data->Type.SensorType == FLAG_CH4_TYPE;
                writeTempCompAfterPrimary = false;
                if (canWriteTempComp)
                {
                    sgitemArr.at(index)->SetTempComp(newTCompSettings);
                    queryStatus->setText("Запись ТК датчику " + QString::number(addr));
                    setResponseNA();
                    workflow.currentMode = app::workflow::Mode::WaitWriteOk;
                    return;
                }
            }
            verifyData(true);
        }
        else
        {
            writeTempCompAfterPrimary = false;
            verifyData(false);
        }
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
    if(!deviceBackend->IsPortOpen())
    {
        refreshActionButtonsState();
        return;
    }
    int tabIndex = ui->tabWidget->currentIndex();
    if(tabIndex != Tabs::workModeTab && tabIndex != Tabs::calibrationTab)
    {
        refreshActionButtonsState();
        return;
    }
    const int activeDeviceCount = tabIndex == Tabs::workModeTab
        ? kWorkDeviceCount
        : kCalibrationDeviceCount;
    const int activeMaxIndex = activeDeviceCount - 1;
    if (workflow.pollIndex < 0 || workflow.pollIndex > activeMaxIndex)
        workflow.pollIndex = 0;

    int excludedInActiveRange = 0;
    for (int i = 0; i < activeDeviceCount; ++i)
    {
        if (excluded.contains(i))
            ++excludedInActiveRange;
    }
    int addr = ui->addrSpinBox3->value();
    auto* table = tabIndex == Tabs::workModeTab ? ui->workModeTableWidget : ui->calibrationTableWidget;

    if(workflow.currentMode == app::workflow::Mode::WaitConnect)
    {
        const auto state = sgitemArr.at(workflow.pollIndex)->GetState();
        if (state.Bisy)
        {
            refreshActionButtonsState();
            return;
        }

        if(!state.Connected)
        {
            if(!excluded.contains(workflow.pollIndex))
            {
                clearOpenSystemInfoWindow(addr + workflow.pollIndex);
                clearRow(table, workflow.pollIndex);
                table->item(workflow.pollIndex, 0)->setText("ОБРЫВ");
            }
            workflow.advancePollIndex(excluded, activeMaxIndex);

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
        if(excludedInActiveRange == activeDeviceCount)
        {
            queryStatus->clear();
            setResponseNA();
            currProtocol->setText("Протокол: N/A");
        }
        else
        {
            if(excluded.contains(workflow.pollIndex))
                workflow.advancePollIndex(excluded, activeMaxIndex);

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
             {
                 refreshActionButtonsState();
                 return;
             }

             if(state.NoError)
             {
                 auto buff = sgitemArr.at(workflow.pollIndex)->Result();

                 if(buff != nullptr)
                 {
                     const int absoluteAddr = addr + workflow.pollIndex;
                     appendTrendSample(absoluteAddr, *buff);
                     updateOpenSystemInfoWindow(absoluteAddr, *buff, sgitemArr.at(workflow.pollIndex)->Capabilities());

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

                     if(tabIndex == Tabs::workModeTab || tabIndex == Tabs::calibrationTab)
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
                     }

                     if(tabIndex == Tabs::workModeTab)
                     {
                          if(buff->iFlags.TempThresold1)
                             table->item(workflow.pollIndex,6)->setText("ТП I");
                          else if(buff->iFlags.TempThresold2)
                             table->item(workflow.pollIndex,6)->setText("ТП II");
                          else
                            table->item(workflow.pollIndex,6)->setText("");
                     }

                    table->verticalHeaderItem(workflow.pollIndex)->setText(QString::number(buff->Nnum));
                    const auto protocol = sgitemArr.at(workflow.pollIndex)->Protocol();
                    if (tabIndex == Tabs::calibrationTab &&
                        protocol != device::ActiveProtocol::Legacy &&
                        buff->Type.SensorType == FLAG_CH4_TYPE &&
                        activate.GetKeyInfo("tcomp") &&
                        !tempCompTableOk)
                    {
                        setRowColor(table, workflow.pollIndex, ::ui::theme::kTempCompInvalidMark);
                    }
                    else if (protocol == device::ActiveProtocol::Legacy)
                    {
                        setRowColor(table, workflow.pollIndex, ::ui::theme::kLegacyMark);
                    }
                    setResponseOk();
                 }
                 else
                 {
                     clearOpenSystemInfoWindow(addr + workflow.pollIndex);
                     clearRow(table, workflow.pollIndex);
                     table->item(workflow.pollIndex, 0)->setText("ОБРЫВ");
                     table->verticalHeaderItem(workflow.pollIndex)->setText("");
                     setResponseNoReply();
                 }
             }
             else
             {
                 clearOpenSystemInfoWindow(addr + workflow.pollIndex);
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
          workflow.advancePollIndex(excluded, activeMaxIndex);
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
        {
            refreshActionButtonsState();
            return;
        }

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

    refreshActionButtonsState();
}

void MainWindow::timerOverflow3()
{
    if(!deviceBackend->IsPortOpen()) return;
    if(ui->tabWidget->currentIndex() != Tabs::systemInfoTab) return;
    int addr = ui->addrSpinBox4->value();
    auto table = ui->systemInfoTableWidget;
    int index = kDedicatedDeviceSessionIndex;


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

    if (hasExtendedInfo)
        table->item(0, 0)->setText(QString("%1.%2.%3").arg(data.vMaj).arg(data.vMin).arg(data.vBuild));
    else
        table->item(0, 0)->setText(QString("%1.%2 (limited)").arg(data.vMaj).arg(data.vMin));

    table->item(1,0)->setText(QString::fromStdString(data.PGS0.toString(4)));
    table->item(2,0)->setText(QString::fromStdString(data.uPGS0.toString(4)));
    table->item(3,0)->setText(QString::fromStdString(data.PGS1.toString(4)));
    table->item(4,0)->setText(QString::fromStdString(data.uPGS1.toString(4)));
    table->item(5,0)->setText(QString::fromStdString(data.PGS2.toString(4)));
    table->item(6,0)->setText(QString::fromStdString(data.uPGS2.toString(4)));
    table->item(7,0)->setText(QString::fromStdString(data.A1.toString(4)));
    table->item(8,0)->setText(QString::fromStdString(data.B1.toString(4)));
    table->item(9,0)->setText(QString::fromStdString(data.A2.toString(4)));
    table->item(10,0)->setText(QString::fromStdString(data.B2.toString(4)));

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

    table->item(11,0)->setText(inf1);
    table->item(12,0)->setText(inf2);
    table->item(13,0)->setText(inf3);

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
    table->item(14,0)->setText(str);

    table->item(15,0)->setText(QString::number(data.P1cnt));
    table->item(16,0)->setText(QString::number(data.P2cnt));
    table->item(17,0)->setText(QString::number(data.Prcnt));
    table->item(18,0)->setText(QString::number(data.tP1cnt));
    table->item(19,0)->setText(hasTempThresholds ? QString::number(data.tP2cnt) : "N/A");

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

    table->item(20,0)->setText(str);
    table->item(21,0)->setText(QString::number(data.rT));
    table->item(22,0)->setText(QString::number(data.dT));
    table->item(23,0)->setText(hasTempComp ? QString::fromStdString(data.tcC0.toString(4)) : "N/A");
    table->item(24,0)->setText(hasTempComp ? QString::fromStdString(data.tcC1.toString(4)) : "N/A");
    table->item(25,0)->setText(hasTempComp ? QString::fromStdString(data.tcC2.toString(4)) : "N/A");
    table->item(26,0)->setText(hasTempComp ? QString::fromStdString(data.tcC3.toString(4)) : "N/A");
    table->item(27,0)->setText(hasTempComp ? QString::number(data.tcT0) : "N/A");
    table->item(28,0)->setText(hasTempComp ? QString::number(data.tcT1) : "N/A");
    table->item(29,0)->setText(hasTempComp ? QString::number(data.tcT2) : "N/A");
}

void MainWindow::timerOverflow4()
{
    if(!deviceBackend->IsPortOpen()) return;
    if(ui->tabWidget->currentIndex() != Tabs::tempCompTab) return;
    int addr = ui->addrSpinBox5->value();
    auto table = ui->systemInfoTableWidget;
    int index = kDedicatedDeviceSessionIndex;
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
