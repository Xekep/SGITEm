#include <QLabel>
#include <QListWidget>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QMouseEvent>
#include <QStandardPaths>
#include <QToolButton>
#include <QtTest>

#include "app/core/localenumeric.h"
#include "app/core/settings.h"
#include "app/core/utf8text.h"
#include "app/features/pollingvisualsfeature.h"
#include "app/features/portlifecyclefeature.h"
#include "app/features/rangewritefeature.h"
#include "app/presentation/controllers/statusbarcoordinator.h"
#include "app/presentation/controllers/contextmenu/menucoordinator.h"
#include "app/presentation/models/operationfeedback.h"
#include "app/presentation/presenters/portcontrolspresenter.h"
#include "app/presentation/presenters/writeoperationspresenter.h"
#include "app/ui/windows/loadingwindow.h"
#include "app/ui/windows/progresswindow.h"
#include "app/orchestration/calibrationorchestrator.h"
#include "app/orchestration/pollingtableorchestrator.h"
#include "app/presentation/controllers/polling/pollenginecontroller.h"
#include "app/presentation/presenters/devicetablepresenter.h"
#include "app/presentation/presenters/calibration/calibrationwritepresenter.h"
#include "app/presentation/presenters/polling/pollrowstylepresenter.h"
#include "app/presentation/presenters/resetpresenter.h"
#include "app/ui/theme.h"
#include "app/ui/windows/calibrationtab.h"
#include "app/ui/windows/primarysettingstab.h"
#include "app/ui/windows/workmodetab.h"
#include "ui_mainwindow.h"

namespace
{
using app::presentation::presenters::DeviceTablePresenter;
using app::ui::tabs::CalibrationTab;
using app::ui::tabs::PrimarySettingsTab;
using app::ui::tabs::WorkModeTab;

struct WindowFixture
{
    WindowFixture()
    {
        ui.setupUi(&window);
        window.resize(1300, 900);
    }

    QMainWindow window;
    Ui::MainWindow ui;
};
} // namespace

class DesktopUiTest final : public QObject
{
    Q_OBJECT

private slots:
    void operationFeedbackRoutesDialogsById();
    void queuedOperationsOwnProgress();
    void queueChecksOperationTarget();
    void calibrationResetGuardsTargetAcrossRangeChanges();
    void singleCalibrationRetriesSurviveBusCleanup();
    void temperatureBroadcastIsIssuedOncePerOperation();
    void calibrationResetDrainAndConfirmationHaveSeparateLifetimes();
    void portControlsFollowLifecycleEvents();
    void pollingRowsAcrossTabs();
    void pollingTableRangePreservesExclusionsAndReadings();
    void discoveryHidesMissingRowsInBothTables();
    void discoveryIsAvailableWithoutADeviceRow();
    void pollingHeaderGesturesNotifyRuntime();
    void calibrationBatchKeepsQueuedRequestsIndependent();
    void calibrationBatchRejectsShiftedSession();
    void stopwatchHeaderAndTrip();
    void calibrationWarningAndRecovery();
    void calibrationGasSelectorAndEditor();
    void calibrationHeaderCtrlSelection();
    void calibrationActionFollowsInputsAndSelection();
    void primarySettingsReadFeedback();
    void primaryWriteAcrossTabs();
    void addressedResetResult_data();
    void addressedResetResult();
    void addressedResetDoesNotConfirmFromAnotherSession();
};

void DesktopUiTest::pollingRowsAcrossTabs()
{
    WindowFixture fixture;
    WorkModeTab work(&fixture.ui);
    CalibrationTab calibration(&fixture.ui);
    work.SetupLayout();
    calibration.SetupLayout();
    auto* workTable = work.Table();
    auto* calibrationTable = calibration.Table();
    QVERIFY(workTable);
    QVERIFY(calibrationTable);
    fixture.ui.tabWidget->setCurrentWidget(fixture.ui.workModeTab);
    fixture.window.show();

    const QVector<int> excluded{1};
    app::features::PollingVisualsFeature visuals;
    visuals.Initialize(workTable->rowCount());
    visuals.MarkRowStale(0, excluded, [](int) { return true; });
    visuals.SetNoReply(2, true);
    const auto stateAt = [&](int row) {
        return visuals.CurrentState(row, excluded, [](int) { return true; }, [](int row) { return row == 3; });
    };
    app::presentation::polling::PollRowStylePresenter rowStyle;
    const auto checkRows = [&](QTableWidget* table) {
        for (int row = 0; row < 4; ++row)
        {
            table->setItem(row, 0, new QTableWidgetItem(QStringLiteral("reading")));
            table->setVerticalHeaderItem(row, new QTableWidgetItem(QString::number(row + 1)));
        }
        rowStyle.RedrawRows({table, 2, stateAt});
        QCOMPARE(table->item(0, 0)->background().color(), ui::theme::kStaleDataMark);
        QCOMPARE(table->item(0, 0)->text(), QStringLiteral("reading"));
        QCOMPARE(table->item(1, 0)->background().color(), ui::theme::kDisabled);
        QVERIFY(table->item(1, 0)->text().isEmpty());
        QCOMPARE(table->item(2, 0)->background().color(), ui::theme::kNoReply);
        QCOMPARE(table->verticalHeaderItem(2)->background().color(), ui::theme::kRequest);
        QCOMPARE(table->item(3, 0)->background().color(), ui::theme::kLegacyMark);
    };
    checkRows(workTable);

    fixture.ui.tabWidget->setCurrentWidget(fixture.ui.calibrationTab);
    checkRows(calibrationTable);
    QVERIFY(visuals.ToggleHideExcludedRows());
    visuals.ApplyRowVisibility(workTable, calibrationTable, 4, excluded);
    QVERIFY(workTable->isRowHidden(1));
    QVERIFY(calibrationTable->isRowHidden(1));
    QVERIFY(!calibrationTable->isRowHidden(2));
    const auto rowPoint = calibrationTable->visualItemRect(calibrationTable->item(2, 0)).center();
    QCOMPARE(calibration.ResolveContextMenuRow(rowPoint, 4).value_or(-1), 2);
    QVERIFY(!calibration.ResolveContextMenuRow(rowPoint, 2).has_value());

    fixture.ui.tabWidget->setCurrentWidget(fixture.ui.workModeTab);
    rowStyle.RedrawRows({workTable, 2, stateAt});
    QCOMPARE(workTable->item(0, 0)->background().color(), ui::theme::kStaleDataMark);
}

void DesktopUiTest::pollingTableRangePreservesExclusionsAndReadings()
{
    QTableWidget work(5, 1);
    QTableWidget calibration(5, 1);
    calibration.setSelectionBehavior(QAbstractItemView::SelectRows);
    app::features::PollingVisualsFeature visuals;
    visuals.Initialize(work.rowCount());
    const int pollIndex = -1;
    app::orchestration::PollingTableOrchestrator tables(visuals);
    tables.Bind(work, calibration, pollIndex, [](int) { return true; }, [](int) { return false; });
    tables.SetRange(10, 4);
    tables.RestoreRowsForCurrentRange();
    QCOMPARE(tables.ExcludedRows(), QVector<int>{4});
    work.item(2, 0)->setText(QStringLiteral("work at 12"));
    calibration.item(2, 0)->setText(QStringLiteral("calibration at 12"));
    tables.CacheRowState(12, 2, true, false);

    calibration.selectRow(1);
    QVERIFY(tables.SetRowExcluded(1, true));
    QVERIFY(!tables.SetRowExcluded(1, true));
    QVERIFY(!tables.SetRowExcluded(4, false));
    tables.SyncExcludedRowInteractivity();
    QVERIFY(calibration.selectionModel()->selectedRows().isEmpty());
    QVERIFY(!calibration.item(1, 0)->flags().testFlag(Qt::ItemIsSelectable));
    QCOMPARE(calibration.item(1, 0)->background().color(), ui::theme::kDisabled);

    tables.SetRange(12, 2);
    tables.RestoreRowsForCurrentRange();
    QCOMPARE(tables.ExcludedRows(), (QVector<int>{2, 3, 4}));
    QCOMPARE(work.item(0, 0)->text(), QStringLiteral("work at 12"));
    QCOMPARE(calibration.item(0, 0)->text(), QStringLiteral("calibration at 12"));
    QCOMPARE(work.item(0, 0)->background().color(), ui::theme::kNoReply);

    tables.SetRange(11, 3);
    tables.RestoreRowsForCurrentRange();
    tables.SyncExcludedRowInteractivity();
    QCOMPARE(tables.ExcludedRows(), (QVector<int>{0, 3, 4}));
    QCOMPARE(work.item(1, 0)->text(), QStringLiteral("work at 12"));
    QVERIFY(!calibration.item(0, 0)->flags().testFlag(Qt::ItemIsSelectable));
    QVERIFY(calibration.item(1, 0)->flags().testFlag(Qt::ItemIsSelectable));
    QVERIFY(tables.ToggleHideExcludedRows());
    QVERIFY(work.isRowHidden(0));
    QVERIFY(calibration.isRowHidden(0));
    QVERIFY(!calibration.isRowHidden(1));
    QVERIFY(tables.SetRowExcluded(0, false));
    tables.ApplyRowVisibility();
    tables.SyncExcludedRowInteractivity();
    QVERIFY(!work.isRowHidden(0));
    QVERIFY(calibration.item(0, 0)->flags().testFlag(Qt::ItemIsSelectable));
}

void DesktopUiTest::discoveryHidesMissingRowsInBothTables()
{
    QTableWidget work(128, 1);
    QTableWidget calibration(128, 1);
    calibration.setSelectionBehavior(QAbstractItemView::SelectRows);
    calibration.setItem(0, 0, new QTableWidgetItem());
    app::features::PollingVisualsFeature visuals;
    visuals.Initialize(work.rowCount());
    const int pollIndex = 0;
    app::orchestration::PollingTableOrchestrator tables(visuals);
    tables.Bind(work, calibration, pollIndex, [](int) { return false; }, [](int) { return false; });
    tables.SetRange(1, 128);
    QVERIFY(tables.SetRowExcluded(63, true));
    calibration.selectRow(0);
    QVERIFY(!calibration.selectionModel()->selectedRows().isEmpty());

    tables.ApplyDiscoveredAddresses({1, 64, 128});
    QCOMPARE(tables.ActiveCount(), 128);
    QCOMPARE(tables.AddressAt(127), 128);
    QVERIFY(!tables.ExcludedRows().contains(63));
    QCOMPARE(tables.ExcludedRows().size(), 125);
    QVERIFY(calibration.selectionModel()->selectedRows().isEmpty());
    for (auto* table : {&work, &calibration})
    {
        QVERIFY(!table->isRowHidden(0));
        QVERIFY(table->isRowHidden(1));
        QVERIFY(!table->isRowHidden(63));
        QVERIFY(!table->isRowHidden(127));
    }

    tables.ApplyDiscoveredAddresses({10, 12});
    QCOMPARE(tables.ActiveCount(), 3);
    QCOMPARE(tables.AddressAt(0), 10);
    QVERIFY(work.isRowHidden(1));
    QVERIFY(calibration.isRowHidden(3));
    tables.ApplyDiscoveredAddresses({});
    QCOMPARE(tables.AddressAt(0), 10);
    QCOMPARE(tables.ActiveCount(), 3);
}

void DesktopUiTest::discoveryIsAvailableWithoutADeviceRow()
{
    QMainWindow owner;
    QTableWidget table(0, 1, &owner);
    owner.show();
    using app::presentation::controllers::MenuCoordinator;
    MenuCoordinator menus;
    int starts = 0;
    int menuActionCount = 0;
    QString menuActionText;
    const auto selectDiscovery = [&]() {
        QTimer::singleShot(0, &owner, [&]() {
            auto* menu = owner.findChild<QMenu*>();
            if (menu == nullptr)
                return;
            const auto actions = menu->actions();
            menuActionCount = actions.size();
            if (actions.isEmpty())
            {
                menu->close();
                return;
            }
            menuActionText = actions.constLast()->text();
            menu->setActiveAction(actions.constLast());
            QTest::keyClick(menu, Qt::Key_Return);
        });
    };

    MenuCoordinator::WorkContext work;
    work.table = &table;
    work.parent = &owner;
    work.onDiscovery = [&]() { ++starts; };
    selectDiscovery();
    QVERIFY(menus.HandleWork(work));
    QCOMPARE(menuActionCount, 1);
    QCOMPARE(menuActionText, app::core::utf8::u8s(u8"Автопоиск"));
    QCOMPARE(starts, 1);

    MenuCoordinator::CalibrationContext calibration;
    calibration.table = &table;
    calibration.parent = &owner;
    calibration.onDiscovery = work.onDiscovery;
    menuActionText.clear();
    selectDiscovery();
    QVERIFY(menus.HandleCalibration(calibration));
    QCOMPARE(menuActionCount, 1);
    QCOMPARE(menuActionText, app::core::utf8::u8s(u8"Автопоиск"));
    QCOMPARE(starts, 2);
}

void DesktopUiTest::pollingHeaderGesturesNotifyRuntime()
{
    QTableWidget work(4, 1);
    QTableWidget calibration(4, 1);
    app::features::PollingVisualsFeature visuals;
    visuals.Initialize(work.rowCount());
    const int pollIndex = -1;
    QVector<QPair<int, bool>> changes;
    int refreshes = 0;
    app::orchestration::PollingTableOrchestrator tables(visuals);
    tables.Bind(work, calibration, pollIndex, [](int row) { return row != 2; }, [](int) { return false; },
        {.onRowChanged = [&](int row, bool excluded) { changes.append({row, excluded}); },
         .refreshStopwatch = [&]() { ++refreshes; }});
    tables.SetRange(1, 3);
    work.show();

    auto* vertical = work.verticalHeader()->viewport();
    const QPoint point(vertical->width() / 2, work.verticalHeader()->sectionSize(0) / 2);
    QMouseEvent press(QEvent::MouseButtonPress, point, vertical->mapToGlobal(point), Qt::LeftButton,
                      Qt::LeftButton, Qt::NoModifier);
    QMouseEvent release(QEvent::MouseButtonRelease, point, vertical->mapToGlobal(point), Qt::LeftButton,
                        Qt::NoButton, Qt::NoModifier);
    QVERIFY(tables.HandleHeaderDragEvent(vertical, &press, &work));
    QVERIFY(tables.HandleHeaderDragEvent(vertical, &release, &work));
    QCOMPARE(changes, (QVector<QPair<int, bool>>{{0, true}}));

    auto* horizontal = work.horizontalHeader()->viewport();
    const QPoint headerPoint(2, 2);
    QMouseEvent bulk(QEvent::MouseButtonDblClick, headerPoint, horizontal->mapToGlobal(headerPoint),
                     Qt::RightButton, Qt::RightButton, Qt::NoModifier);
    QCOMPARE(tables.HandleBulkExcludeEvent(horizontal, &bulk, &work, 4).value_or(-1), 1);
    QCOMPARE(changes, (QVector<QPair<int, bool>>{{0, true}, {2, true}}));
    QCOMPARE(refreshes, 2);
}

void DesktopUiTest::calibrationBatchKeepsQueuedRequestsIndependent()
{
    using namespace app::workflow;
    using app::presentation::presenters::CalibrationWritePresenter;
    WorkflowController workflow;
    app::presentation::controllers::OperationQueueController queue;
    const app::presentation::presenters::OperationQueuePresenter presenter;
    app::presentation::presenters::OperationQueuePresenter::Context queueContext{workflow, queue, false};
    queue.Enqueue({Mode::WriteCalibAll, {}, 41, CalibrationBatchRequest{{12}, 0, 101, {numeric::fixed(3)}, {}}});
    queue.Enqueue({Mode::WriteCalibAll, {}, 42, CalibrationBatchRequest{{14}, 0, 202, {numeric::fixed(4)}, {}}});
    const QVector<int> excluded;
    const CalibrationWritePresenter calibration;
    QVector<int> writtenAddresses, concentrations, organizations, completedIds;
    bool writeFinished = false;
    CalibrationWritePresenter::BatchCalibrationContext context{
        .workflow = workflow, .excluded = excluded, .calibrationDeviceCount = 5, .baseAddr = 10,
        .getSnapshot = [&](int session) {
            device::DeviceSnapshot snapshot;
            auto data = std::make_shared<protocol::model::SgitemData>();
            data->Nnum = static_cast<uint8_t>(10 + session);
            data->Type.SensorType = FLAG_CH4_TYPE;
            snapshot.data = data;
            snapshot.state.Connected = true;
            snapshot.state.NoError = true;
            snapshot.state.lastWriteResult = writeFinished ? domain::DeviceOpResult::Success
                                                          : domain::DeviceOpResult::Unknown;
            QElapsedTimer timer;
            timer.start();
            snapshot.lastSuccessfulReadMonotonicMs = timer.msecsSinceReference();
            return snapshot;
        },
        .setGasMix1 = [&](int session, numeric::fixed value, uint orgId) {
            writtenAddresses.append(10 + session);
            concentrations.append(static_cast<int>(value.toFloat()));
            organizations.append(static_cast<int>(orgId));
        },
        .onDataSent = [](const QString&, bool success) { QVERIFY(success); },
        .markPollingRowStale = [](int) {},
        .onEndSending = [&]() { completedIds.append(workflow.takeUiOperationId()); },
        .ensureExclusiveWriteWindow = [](int) { return true; },
        .releaseExclusiveWriteWindow = []() {},
        .isBusIdle = []() { return true; }
    };
    for (const int expectedId : {41, 42})
    {
        QVERIFY(presenter.TryStart(queueContext));
        QCOMPARE(workflow.state.uiOperationId, expectedId);
        QVERIFY(!presenter.TryStart(queueContext));
        writeFinished = false;
        calibration.TickBatch(context);
        QVERIFY(workflow.activeCalibrationBatch());
        writeFinished = true;
        calibration.TickBatch(context);
        QVERIFY(!workflow.activeCalibrationBatch());
    }
    QCOMPARE(writtenAddresses, (QVector<int>{12, 14}));
    QCOMPARE(concentrations, (QVector<int>{3, 4}));
    QCOMPARE(organizations, (QVector<int>{101, 202}));
    QCOMPARE(completedIds, (QVector<int>{41, 42}));
}

void DesktopUiTest::calibrationBatchRejectsShiftedSession()
{
    using namespace app::workflow;
    using app::presentation::presenters::CalibrationWritePresenter;
    WorkflowController workflow;
    workflow.startCalibrationBatch(CalibrationBatchRequest{{12}});
    const QVector<int> excluded;
    QVector<int> connectedAddresses;
    int failures = 0;
    int finishes = 0;
    const CalibrationWritePresenter calibration;
    CalibrationWritePresenter::BatchCalibrationContext context{
        .workflow = workflow, .excluded = excluded, .calibrationDeviceCount = 5, .baseAddr = 10,
        .connectDevice = [&](int, int address) { connectedAddresses.append(address); },
        .getSnapshot = [](int) { return device::DeviceSnapshot{}; },
        .onDataSent = [&](const QString& text, bool success) {
            QVERIFY(!success);
            QVERIFY(text.contains(QStringLiteral("12")));
            ++failures;
        },
        .onEndSending = [&]() { ++finishes; },
        .ensureExclusiveWriteWindow = [](int) { return true; },
        .releaseExclusiveWriteWindow = []() {}
    };
    calibration.TickBatch(context);
    QCOMPARE(connectedAddresses, QVector<int>{12});
    context.baseAddr = 11;
    calibration.TickBatch(context);
    calibration.TickBatch(context);
    QCOMPARE(connectedAddresses, QVector<int>{12});
    QCOMPARE(failures, 1);
    QCOMPARE(finishes, 1);
    QCOMPARE(workflow.mode(), Mode::SendRequestData);
}

void DesktopUiTest::stopwatchHeaderAndTrip()
{
    WindowFixture fixture;
    WorkModeTab work(&fixture.ui);
    auto* table = work.Table();
    table->setRowCount(2);
    table->setColumnCount(9);
    QVector<WorkModeTab::StopwatchRow> rows{{1, 0, true, false}, {2, 0, true, true}};
    work.SetupLayout([&]() { work.RefreshStopwatch(rows, true); });
    fixture.ui.tabWidget->setCurrentWidget(fixture.ui.workModeTab);
    fixture.window.show();

    auto* header = table->horizontalHeader();
    auto* viewport = header->viewport();
    auto* indicator = viewport->findChild<QToolButton*>(QStringLiteral("workModeStopwatchHeaderIndicator"));
    QVERIFY(indicator);
    QVERIFY(indicator->isVisible());
    QVERIFY(!indicator->isChecked());
    QTest::mouseClick(viewport, Qt::LeftButton, Qt::NoModifier, indicator->geometry().center());
    QVERIFY(indicator->isChecked());
    QCOMPARE(header->logicalIndexAt(indicator->geometry().center()), WorkModeTab::kTriggerTimeColumn);
    QVERIFY(!table->item(0, WorkModeTab::kTriggerTimeColumn)->text().isEmpty());
    QVERIFY(table->item(1, WorkModeTab::kTriggerTimeColumn)->text().isEmpty());

    QElapsedTimer trip;
    trip.start();
    rows[0].tripStartedMonotonicMs = trip.msecsSinceReference();
    QCOMPARE(work.RefreshStopwatch(rows, false), QVector<int>{0});
    QCOMPARE(table->item(0, WorkModeTab::kTriggerTimeColumn)->font().weight(), QFont::ExtraBold);
    QVERIFY(work.RefreshStopwatch(rows, false).isEmpty());

    fixture.ui.tabWidget->setCurrentWidget(fixture.ui.calibrationTab);
    QVERIFY(!indicator->isVisible());
    fixture.ui.tabWidget->setCurrentWidget(fixture.ui.workModeTab);
    QVERIFY(indicator->isVisible());
    QVERIFY(indicator->isChecked());
    QTest::mouseClick(viewport, Qt::LeftButton, Qt::NoModifier, indicator->geometry().center());
    QVERIFY(!indicator->isChecked());
    QVERIFY(table->item(0, WorkModeTab::kTriggerTimeColumn)->text().isEmpty());
}

void DesktopUiTest::calibrationHeaderCtrlSelection()
{
    WindowFixture fixture;
    CalibrationTab calibration(&fixture.ui);
    calibration.SetupLayout();
    auto* table = calibration.Table();
    table->setRowCount(4);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    fixture.ui.tabWidget->setCurrentWidget(fixture.ui.calibrationTab);
    fixture.window.show();
    auto* header = table->verticalHeader();
    auto* viewport = header->viewport();

    const auto send = [&](QEvent::Type type, int row, Qt::MouseButton button, Qt::MouseButtons buttons) {
        const QPoint point(viewport->width() / 2, header->sectionViewportPosition(row) + header->sectionSize(row) / 2);
        QMouseEvent event(type, point, viewport->mapToGlobal(point), button, buttons, Qt::ControlModifier);
        return calibration.HandleHeaderCtrlSelection(viewport, &event, 3);
    };
    QVERIFY(send(QEvent::MouseButtonPress, 0, Qt::LeftButton, Qt::LeftButton));
    QVERIFY(send(QEvent::MouseMove, 2, Qt::NoButton, Qt::LeftButton));
    QCOMPARE(calibration.SelectedRows(), (QVector<int>{0, 1, 2}));
    QVERIFY(send(QEvent::MouseMove, 1, Qt::NoButton, Qt::LeftButton));
    QVERIFY(send(QEvent::MouseButtonRelease, 1, Qt::LeftButton, Qt::NoButton));
    QCOMPARE(calibration.SelectedRows(), (QVector<int>{0, 1}));
    QVERIFY(!send(QEvent::MouseButtonPress, 3, Qt::LeftButton, Qt::LeftButton));

    QVERIFY(send(QEvent::MouseButtonPress, 0, Qt::LeftButton, Qt::LeftButton));
    QVERIFY(send(QEvent::MouseButtonRelease, 0, Qt::LeftButton, Qt::NoButton));
    QCOMPARE(calibration.SelectedRows(), QVector<int>{1});
}

void DesktopUiTest::primaryWriteAcrossTabs()
{
    using app::workflow::Mode;
    using app::presentation::polling::PollEngineController;
    app::workflow::WorkflowController workflow;
    app::presentation::controllers::OperationQueueController queue;
    app::presentation::presenters::OperationQueuePresenter presenter;
    PollEngineController controller;
    constexpr int sessionIndex = 32;
    int writeTicks = 0;
    int acquisitions = 0;
    int releases = 0;
    int canceledOperation = 0;
    bool transportIdle = false;
    PollEngineController::SettingsContext context{
        .portOpen = true,
        .settingsTabActive = true,
        .sessionIndex = sessionIndex,
        .workflow = workflow,
        .operationQueue = queue,
        .operationQueuePresenter = presenter,
        .ensureExclusiveWriteWindow = [&](int session) {
            if (session != sessionIndex)
                return false;
            ++acquisitions;
            return transportIdle;
        },
        .releaseExclusiveWriteWindow = [&]() { ++releases; },
        .runSettingsFlow = [&](int, int) { ++writeTicks; },
        .onPortUnavailable = [&]() {
            canceledOperation = workflow.takeUiOperationId();
            workflow.resumePolling();
        },
        .refreshActionButtons = []() {}
    };

    QVERIFY(workflow.startOperation(Mode::WriteCalib,
                                   app::workflow::RangeSessionTarget{{0}, {1}}));
    queue.Enqueue({Mode::WriteSettings, {}, 42});
    controller.TickSettings(context);
    QCOMPARE(writeTicks, 0);
    QVERIFY(!queue.Empty());

    context.settingsTabActive = false;
    workflow.resumePolling();
    controller.TickSettings(context);
    QCOMPARE(workflow.mode(), Mode::WriteSettings);
    QCOMPARE(workflow.state.uiOperationId, 42);
    QVERIFY(queue.Empty());
    QCOMPARE(acquisitions, 1);
    QCOMPARE(writeTicks, 0);

    transportIdle = true;
    controller.TickSettings(context);
    context.writeStarted = true;
    transportIdle = false;
    controller.TickSettings(context);
    QCOMPARE(acquisitions, 2);
    QCOMPARE(writeTicks, 2);

    context.portOpen = false;
    controller.TickSettings(context);
    QCOMPARE(canceledOperation, 42);
    QCOMPARE(releases, 1);
    QCOMPARE(writeTicks, 2);

    context.portOpen = true;
    controller.TickSettings(context);
    QCOMPARE(workflow.mode(), Mode::SendRequestData);
    QCOMPARE(writeTicks, 2);
}

void DesktopUiTest::calibrationWarningAndRecovery()
{
    WindowFixture fixture;
    CalibrationTab calibration(&fixture.ui);
    calibration.SetupLayout();
    auto* table = calibration.Table();
    QVERIFY(table);
    for (int column = 0; column < 7; ++column)
        table->setItem(0, column, new QTableWidgetItem);
    table->setVerticalHeaderItem(0, new QTableWidgetItem);

    protocol::model::SgitemData data{};
    data.Type.SensorType = FLAG_CH4_TYPE;
    data.Nnum = 7;
    data.Snum = 1234;
    data.C = 8;
    data.PGS0 = 1;
    data.PGS1 = 2;
    data.PGS2 = 3;
    data.uPGS0 = 1;
    data.uPGS1 = 2;
    data.uPGS2 = 3;
    data.A1 = 2;
    data.A2 = 1;
    data.tcC0 = data.tcC1 = data.tcC2 = data.tcC3 = 1;
    DeviceTablePresenter::ApplyPollingSuccess(table, 0, 7, data, false, false, false);
    QCOMPARE(table->item(0, 0)->text(), QStringLiteral("CH4"));
    QCOMPARE(table->item(0, 1)->text(), QStringLiteral("1234"));
    QCOMPARE(table->verticalHeaderItem(0)->text(), QStringLiteral("7"));
    QVERIFY(table->item(0, 3)->text().endsWith(u'*'));

    data.A2 = 3;
    DeviceTablePresenter::ApplyPollingSuccess(table, 0, 7, data, false, false, false);
    QVERIFY(!table->item(0, 3)->text().isEmpty());
    QVERIFY(!table->item(0, 3)->text().endsWith(u'*'));
    DeviceTablePresenter::ApplyPollingNoReply(table, 0, 7);
    QVERIFY(table->item(0, 3)->text().isEmpty());
    QCOMPARE(table->item(0, 0)->background().color(), ui::theme::kNoReply);
}

void DesktopUiTest::calibrationGasSelectorAndEditor()
{
    WindowFixture fixture;
    CalibrationTab calibration(&fixture.ui);
    calibration.SetupLayout();
    fixture.ui.tabWidget->setCurrentWidget(fixture.ui.calibrationTab);
    fixture.window.show();
    auto* gasMix1 = fixture.ui.setGasMix1RadioButton;
    auto* gasMix2 = fixture.ui.setGasMix2RadioButton;
    auto* gasMix3 = fixture.ui.setGasMix3RadioButton;
    QTest::mouseClick(gasMix2, Qt::LeftButton);
    QVERIFY(!gasMix1->isChecked());
    QVERIFY(gasMix2->isChecked());
    QVERIFY(!gasMix3->isChecked());
    QTest::mouseClick(gasMix3, Qt::LeftButton);
    QVERIFY(!gasMix2->isChecked());
    QVERIFY(gasMix3->isChecked());

    auto* table = fixture.ui.methaneTableWidget;
    const auto index = table->model()->index(0, 0);
    QVERIFY(index.isValid());
    QStyleOptionViewItem option;
    auto* delegate = table->itemDelegateForIndex(index);
    auto* editor = qobject_cast<QLineEdit*>(delegate->createEditor(table, option, index));
    QVERIFY(editor);
    QTest::keyClicks(editor, "2,5");
    delegate->setModelData(editor, table->model(), index);
    const QString expected = QStringLiteral("2") + app::core::localenumeric::decimalSeparator() + u'5';
    QCOMPARE(index.data(Qt::EditRole).toString(), expected);
}

void DesktopUiTest::calibrationActionFollowsInputsAndSelection()
{
    QStandardPaths::setTestModeEnabled(true);
    app::core::Settings settings;
    settings.Gas() = {};
    WindowFixture fixture;
    CalibrationTab calibration(&fixture.ui);
    calibration.SetupLayout();
    auto* methane = fixture.ui.methaneTableWidget;
    auto* table = calibration.Table();
    auto* button = fixture.ui.calibrateSelectedButton;
    QVERIFY(table);
    app::orchestration::CalibrationOrchestrator controller;
    calibration.SetGasMixTableValues(settings.Gas());
    QVERIFY(controller.UpdateGasMixes(settings, calibration.ReadGasMixes()).valid);

    const auto eligible = [](int row) { return row == 0; };
    const auto buildPlan = [&] {
        return controller.BuildCalibrationBatchPlan(calibration.SelectedRows(), 4, table->rowCount(), {}, eligible);
    };
    const auto refreshButton = [&] {
        controller.SelectGasMix(1);
        calibration.ApplyActionState(controller.GetActionState(buildPlan(), true));
    };
    refreshButton();
    QVERIFY(button->isEnabled());
    const auto rangePlan = buildPlan();
    QVERIFY(rangePlan.ShouldStart());
    QVERIFY(!rangePlan.useSelectedRowsMode);
    QCOMPARE(rangePlan.targetRows, QVector<int>{0});

    table->selectionModel()->select(table->model()->index(1, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    table->selectionModel()->select(table->model()->index(2, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    refreshButton();
    QVERIFY(!button->isEnabled());
    const auto selectedPlan = buildPlan();
    QVERIFY(selectedPlan.useSelectedRowsMode);
    QVERIFY(!selectedPlan.ShouldStart());

    table->clearSelection();
    const auto previousCo = settings.Gas().carbonMonoxide.gasMix1;
    fixture.ui.carbonMonoxideTableWidget->item(0, 0)->setText(QStringLiteral("11"));
    methane->item(0, 1)->setText(QStringLiteral("invalid"));
    const auto invalid = controller.UpdateGasMixes(settings, calibration.ReadGasMixes());
    QVERIFY(!invalid.valid);
    calibration.ShowGasMixValidation(invalid);
    refreshButton();
    QVERIFY(!button->isEnabled());
    QCOMPARE(methane->item(0, 1)->background().color(), ui::theme::kError);
    QCOMPARE(settings.Gas().carbonMonoxide.gasMix1, previousCo);
    QVERIFY(!buildPlan().ShouldStart());
}

void DesktopUiTest::primarySettingsReadFeedback()
{
    WindowFixture fixture;
    PrimarySettingsTab settings(&fixture.ui);
    settings.SetupLayout(&fixture.window, {});
    fixture.ui.tabWidget->setCurrentWidget(fixture.ui.primarySettingsTab);
    fixture.window.show();
    auto* read = fixture.ui.readSettingsButton;
    auto* viewport = settings.Table()->viewport();
    auto* overlay = viewport->findChild<QWidget*>(QStringLiteral("primaryReadOverlay"));
    auto* frame = settings.Table()->findChild<QWidget*>(QStringLiteral("primaryFeedbackFrame"));
    QVERIFY(read);
    QVERIFY(overlay);
    QVERIFY(frame);
    const auto label = read->text();

    settings.SetReadInProgress(true);
    QVERIFY(settings.ReadInProgress());
    QVERIFY(!read->isEnabled());
    QVERIFY(read->text() != label);
    QVERIFY(overlay->isVisible());
    settings.ClearActionFeedback();
    QVERIFY(overlay->isVisible());
    fixture.window.resize(1400, 950);
    QTRY_COMPARE(overlay->geometry(), viewport->rect());
    QSignalSpy clicked(read, &QAbstractButton::clicked);
    QTest::mouseClick(read, Qt::LeftButton);
    QVERIFY(clicked.isEmpty());

    settings.SetReadInProgress(false);
    QVERIFY(!settings.ReadInProgress());
    QVERIFY(read->isEnabled());
    QCOMPARE(read->text(), label);
    QVERIFY(!overlay->isVisible());
    settings.SetActionFeedback(QStringLiteral("Read failed"), PrimarySettingsTab::FeedbackTone::ReadError);
    QVERIFY(overlay->isVisible());
    QVERIFY(frame->isVisible());
    settings.ClearActionFeedback();
    QVERIFY(!overlay->isVisible());
    QVERIFY(!frame->isVisible());
    QTest::mouseClick(read, Qt::LeftButton);
    QCOMPARE(clicked.size(), 1);
}

void DesktopUiTest::addressedResetResult_data()
{
    QTest::addColumn<int>("result");
    QTest::addColumn<bool>("sent");
    QTest::newRow("transport-failure") << static_cast<int>(domain::DeviceOpResult::TransportError) << false;
    QTest::newRow("unsupported-result") << static_cast<int>(domain::DeviceOpResult::Unsupported) << false;
    QTest::newRow("command-sent") << static_cast<int>(domain::DeviceOpResult::Sent) << true;
}

void DesktopUiTest::addressedResetResult()
{
    QFETCH(int, result);
    QFETCH(bool, sent);
    using app::presentation::presenters::ResetPresenter;
    using namespace app::workflow;
    WorkflowController workflow;
    QVERIFY(workflow.startOperation(Mode::ResetDevice, DeviceAddress{7}));
    domain::DeviceState state{};
    QList<bool> results;
    QString feedback;
    int targetIndex = -1;
    uint8_t targetAddress = 0;
    ResetPresenter::ResetDeviceContext context{
        workflow, 7, 1, 2,
        [&](int) { return state; },
        [&](int index, uint8_t address) {
            targetIndex = index;
            targetAddress = address;
            state.lastWriteResult = static_cast<domain::DeviceOpResult>(result);
        },
        [&](const QString& text, bool success) { feedback = text; results.append(success); },
        []() {},
        [](const QString&) {},
        {}
    };
    ResetPresenter presenter;
    presenter.TickResetDevice(context);
    QCOMPARE(targetIndex, 0);
    QCOMPARE(targetAddress, 7);
    QVERIFY(results.isEmpty());
    presenter.TickResetDevice(context);
    QCOMPARE(results.size(), 1);
    QCOMPARE(workflow.mode(), app::workflow::Mode::SendRequestData);
    QCOMPARE(results.at(0), sent);
    if (sent)
        QVERIFY(feedback.contains(QString::fromUtf8(u8"Команда сброса отправлена")));
}

void DesktopUiTest::addressedResetDoesNotConfirmFromAnotherSession()
{
    using app::presentation::presenters::ResetPresenter;
    using namespace app::workflow;
    WorkflowController workflow;
    QVERIFY(workflow.startOperation(Mode::ResetDevice, DeviceAddress{7}));
    QVector<int> sessions;
    QVector<bool> results;
    ResetPresenter::ResetDeviceContext context{
        .workflow = workflow, .baseAddr = 5, .sessionCount = 3, .timeoutTicks = 2,
        .getState = [&](int index) {
            sessions.append(index);
            domain::DeviceState state{};
            state.lastWriteResult = domain::DeviceOpResult::Sent;
            return state;
        },
        .resetDevice = [&](int index, uint8_t address) {
            QCOMPARE(index, 2);
            QCOMPARE(address, 7);
        },
        .onDataSent = [&](const QString&, bool success) { results.append(success); },
        .onEndSending = []() {},
        .setPendingStatus = [](const QString&) {}
    };
    ResetPresenter presenter;
    presenter.TickResetDevice(context);
    context.baseAddr = 6;
    presenter.TickResetDevice(context);
    QCOMPARE(sessions, QVector<int>{2});
    QCOMPARE(results, QVector<bool>{false});
    QCOMPARE(workflow.mode(), Mode::SendRequestData);
}

void DesktopUiTest::operationFeedbackRoutesDialogsById()
{
    app::presentation::models::OperationFeedback feedback;
    QWidget parent;
    auto* loading = new app::ui::LoadingWindow(feedback, 8, &parent);
    auto* progress = new app::ui::progresswindow(feedback, QStringLiteral("Batch"), 2, 9, &parent);
    auto* canceled = new app::ui::LoadingWindow(feedback, 10, &parent);
    auto* loadingButton = loading->findChild<QPushButton*>(QStringLiteral("pushButton"));
    auto* progressButton = progress->findChild<QPushButton*>(QStringLiteral("pushButton"));
    auto* results = progress->findChild<QListWidget*>(QStringLiteral("listWidget"));
    auto* canceledButton = canceled->findChild<QPushButton*>(QStringLiteral("pushButton"));
    auto* canceledText = canceled->findChild<QLabel*>(QStringLiteral("textLabel"));
    QVERIFY(loadingButton);
    QVERIFY(progressButton);
    QVERIFY(results);
    QVERIFY(canceledButton);
    QVERIFY(canceledText);
    QVERIFY(!loadingButton->isEnabled());
    QVERIFY(!progressButton->isEnabled());

    emit feedback.verificationFinished(9, false);
    emit feedback.progressFinished(8);
    emit feedback.resultReported(8, QStringLiteral("Other operation"), true);
    QVERIFY(!loadingButton->isEnabled());
    QVERIFY(!progressButton->isEnabled());
    QCOMPARE(results->count(), 0);

    emit feedback.verificationFinished(8, true);
    emit feedback.resultReported(9, QStringLiteral("Confirmed"), true);
    emit feedback.progressFinished(9);
    emit feedback.resultReported(9, QStringLiteral("Late reply"), false);
    QVERIFY(loadingButton->isEnabled());
    QVERIFY(progressButton->isEnabled());
    QCOMPARE(results->count(), 1);
    QCOMPARE(results->item(0)->text(), QStringLiteral("Confirmed"));
    QVERIFY(!canceledButton->isEnabled());
    emit feedback.operationCanceled(10, QStringLiteral("Canceled"));
    emit feedback.verificationFinished(10, true);
    QVERIFY(canceledButton->isEnabled());
    QCOMPARE(canceledText->text(), QStringLiteral("Canceled"));
}

void DesktopUiTest::portControlsFollowLifecycleEvents()
{
    using app::features::PortEvent;
    using app::presentation::presenters::PortControlsPresenter;
    WindowFixture fixture;
    QLabel port;
    QLabel query;
    app::presentation::controllers::StatusBarCoordinator status;
    status.Bind(&query, nullptr, &port);
    int refreshSignals = 0;
    int refreshAddresses = 0;
    int refreshActions = 0;
    PortControlsPresenter presenter(
        {*fixture.ui.actionStart, *fixture.ui.actionResetDevices, *fixture.ui.actionSettings,
         *fixture.ui.actionLicenseKey, *fixture.ui.tabWidget, *fixture.ui.workToolbarContainer, 0},
        status, {[&]() { ++refreshSignals; }, [&]() { ++refreshAddresses; }, [&]() { ++refreshActions; }});

    fixture.ui.tabWidget->setCurrentIndex(1);
    presenter.Apply(PortEvent::Started, QStringLiteral("COM17"));
    QCOMPARE(fixture.ui.tabWidget->currentIndex(), 0);
    QVERIFY(!fixture.ui.tabWidget->isHidden());
    QVERIFY(fixture.ui.actionResetDevices->isVisible());
    QVERIFY(!fixture.ui.actionSettings->isEnabled());
    QVERIFY(!fixture.ui.actionLicenseKey->isEnabled());
    QCOMPARE(port.text(), QStringLiteral("COM17"));
    presenter.Apply(PortEvent::ReconnectWaiting, QStringLiteral("COM17"));
    QVERIFY(query.text().contains(QStringLiteral("COM17")));
    presenter.Apply(PortEvent::Recovered, QStringLiteral("COM17"));
    QVERIFY(query.text().contains(QStringLiteral("COM17")));

    presenter.Apply(PortEvent::Stopped, QStringLiteral("COM17"));
    QVERIFY(fixture.ui.tabWidget->isHidden());
    QVERIFY(!fixture.ui.actionResetDevices->isVisible());
    QVERIFY(fixture.ui.actionSettings->isEnabled());
    QVERIFY(fixture.ui.actionLicenseKey->isEnabled());
    QVERIFY(port.text().isEmpty());
    QVERIFY(query.text().isEmpty());
    QCOMPARE(refreshSignals, 2);
    QCOMPARE(refreshAddresses, 1);
    QCOMPARE(refreshActions, 2);
}

void DesktopUiTest::queuedOperationsOwnProgress()
{
    using namespace app::workflow;
    using namespace app::presentation::presenters;
    WorkflowController workflow;
    app::presentation::controllers::OperationQueueController queue;
    OperationQueuePresenter presenter;
    OperationQueuePresenter::Context context{workflow, queue, false};
    QVERIFY(queue.Enqueue({Mode::WriteTempData, {}, 21, {}}));
    QVERIFY(queue.Enqueue({Mode::ResetDevice, DeviceAddress{12}, 22, {}}));
    QVERIFY(presenter.TryStart(context));

    auto* temperature = workflow.activeRangeProgress<TemperatureCorrectionProgress>();
    QVERIFY(temperature);
    temperature->phase = TemperatureCorrectionProgress::Phase::Writing;
    temperature->nextTarget = 2;
    temperature->connectRetries = 1;
    temperature->broadcastHandled = true;

    QVERIFY(!presenter.TryStart(context));
    workflow.transitionTo(Mode::WaitWriteOk);
    QCOMPARE(workflow.mode(), Mode::WriteTempData);
    QCOMPARE(temperature->nextTarget, 2);
    QCOMPARE(workflow.state.uiOperationId, 21);

    workflow.resumePolling();
    QVERIFY(!workflow.activeRangeProgress<TemperatureCorrectionProgress>());
    QVERIFY(presenter.TryStart(context));
    QCOMPARE(workflow.state.uiOperationId, 22);
    const auto* reset = workflow.activeRangeProgress<AddressedResetProgress>();
    QVERIFY(reset);
    QCOMPARE(reset->address.value, 12);
    QCOMPARE(reset->phase, AddressedResetProgress::Phase::Prepare);
    QCOMPARE(reset->waitTicks, 0);

    workflow.resumePolling();
    queue.Enqueue({Mode::WriteTempData, {}, 23, {}});
    QVERIFY(presenter.TryStart(context));
    temperature = workflow.activeRangeProgress<TemperatureCorrectionProgress>();
    QVERIFY(temperature);
    QCOMPARE(temperature->phase, TemperatureCorrectionProgress::Phase::Prepare);
    QCOMPARE(temperature->nextTarget, 0);
    QCOMPARE(temperature->connectRetries, 0);
    QVERIFY(!temperature->broadcastHandled);
}

void DesktopUiTest::queueChecksOperationTarget()
{
    using namespace app::workflow;
    app::presentation::controllers::OperationQueueController queue;
    QVERIFY(!queue.Enqueue({Mode::ResetDevice, RangeSessionTarget{{2}, {12}}, 1}));
    QVERIFY(!queue.Enqueue({Mode::ResetDevice, DeviceAddress{0}, 2}));
    QVERIFY(!queue.Enqueue({Mode::ResetDevice, DeviceAddress{248}, 3}));
    QVERIFY(!queue.Enqueue({Mode::ResetCalibration, DeviceAddress{12}, 4}));
    QVERIFY(!queue.Enqueue({Mode::ResetCalibration, RangeSessionTarget{{-1}, {12}}, 5}));
    QVERIFY(!queue.Enqueue({Mode::WriteCalib, {}, 6}));
    QVERIFY(!queue.Enqueue({Mode::WriteCalibAll, {}, 7}));
    QVERIFY(!queue.Enqueue({Mode::WriteTempData, DeviceAddress{12}, 8}));
    QVERIFY(!queue.Enqueue({Mode::WaitWriteOk, RangeSessionTarget{{2}, {12}}, 9}));
    QVERIFY(queue.Empty());
    QVERIFY(queue.Enqueue({Mode::ResetDevice, DeviceAddress{247}, 10}));
    QVERIFY(queue.Enqueue({Mode::ResetCalibration, RangeSessionTarget{{0}, {1}}, 11}));
}

void DesktopUiTest::calibrationResetGuardsTargetAcrossRangeChanges()
{
    using namespace app::workflow;
    using namespace app::presentation::presenters;
    WorkflowController workflow;
    app::presentation::controllers::OperationQueueController queue;
    OperationQueuePresenter queuePresenter;
    OperationQueuePresenter::Context queueContext{workflow, queue, false};
    app::features::RangeWriteFeature feature;
    WriteOperationsPresenter writes;
    CalibrationWritePresenter calibration;
    ResetPresenter reset;
    QVector<int> reservations;
    QVector<int> reads;
    QVector<int> writesAt;
    QVector<bool> results;
    int releases = 0;
    app::features::RangeWriteFeature::Context context{
        .baseAddr = 10, .workflow = &workflow, .deviceCount = 4, .activePollDeviceCount = 4,
        .ensureExclusiveWriteWindow = [&](int index) { reservations.append(index); return true; },
        .getState = [&](int index) {
            reads.append(index);
            domain::DeviceState state{};
            state.lastWriteResult = domain::DeviceOpResult::Success;
            return state;
        },
        .resetCalibration = [&](int index) { writesAt.append(index); },
        .isBusIdle = []() { return true; },
        .verifyData = [&](bool success) { results.append(success); },
        .releaseExclusiveWriteWindow = [&]() { ++releases; }
    };
    const auto tick = [&]() {
        context.mode = workflow.mode();
        feature.Tick(context, writes, calibration, reset);
    };
    const RangeSessionTarget original{{2}, {12}};
    QVERIFY(queue.Enqueue({Mode::ResetCalibration, original, 1}));
    QVERIFY(queuePresenter.TryStart(queueContext));
    context.baseAddr = 11;
    tick();
    QVERIFY(reservations.isEmpty());
    QVERIFY(writesAt.isEmpty());
    QCOMPARE(results, QVector<bool>{false});

    context.baseAddr = 10;
    QVERIFY(queue.Enqueue({Mode::ResetCalibration, original, 2}));
    QVERIFY(queuePresenter.TryStart(queueContext));
    tick();
    tick();
    QCOMPARE(workflow.mode(), Mode::WaitWriteOk);
    const auto confirming = workflow.activeRangeSession();
    QVERIFY(confirming);
    QCOMPARE(confirming->index.value, 2);
    QCOMPARE(confirming->address.value, 12);
    QCOMPARE(writesAt, QVector<int>{2});
    QCOMPARE(reads, QVector<int>{2});

    context.baseAddr = 11;
    tick();
    QCOMPARE(workflow.mode(), Mode::SendRequestData);
    QCOMPARE(reads, QVector<int>{2});
    QCOMPARE(results, (QVector<bool>{false, false}));
    QCOMPARE(releases, 2);
    QVERIFY(!workflow.activeRangeSession());
}

void DesktopUiTest::singleCalibrationRetriesSurviveBusCleanup()
{
    using namespace app::workflow;
    using namespace app::presentation::presenters;
    WorkflowController workflow;
    QVERIFY(workflow.startOperation(Mode::WriteCalib, RangeSessionTarget{{2}, {12}}));
    int connects = 0;
    QVector<bool> results;
    CalibrationWritePresenter presenter;
    CalibrationWritePresenter::SingleCalibrationContext context{
        .workflow = workflow,
        .getState = [](int) { return domain::DeviceState{}; },
        .connectDevice = [&](int session, int address) {
            QCOMPARE(session, 2);
            QCOMPARE(address, 12);
            ++connects;
        },
        .verifyData = [&](bool success) { results.append(success); }
    };

    for (int tick = 0; tick < 5; ++tick)
    {
        // The exclusive bus helper clears the polling counters on every ready tick.
        workflow.resetWaitConnectState();
        presenter.TickSingle(context);
    }
    QCOMPARE(connects, 3);
    QCOMPARE(results, QVector<bool>{false});
    QCOMPARE(workflow.mode(), Mode::SendRequestData);
    QVERIFY(!workflow.activeRangeProgress<SingleCalibrationProgress>());
}

void DesktopUiTest::temperatureBroadcastIsIssuedOncePerOperation()
{
    using namespace app::workflow;
    using namespace app::presentation::presenters;
    WorkflowController workflow;
    WriteOperationsPresenter presenter;
    const QVector<int> excluded;
    QVector<int> sends;
    int finished = 0;
    WriteOperationsPresenter::TempWriteContext context{
        .workflow = workflow,
        .excluded = excluded,
        .calibrationDeviceCount = 2,
        .baseAddr = 10,
        .tempValue = 7,
        .isConnected = [](int) { return true; },
        .tempCorrWriteScope = [](int) { return device::WriteScope::BroadcastPerBus; },
        .getState = [](int) { return domain::DeviceState{}; },
        .getSnapshot = [](int index) {
            device::DeviceSnapshot snapshot;
            snapshot.state.Connected = true;
            snapshot.state.NoError = true;
            auto data = std::make_shared<protocol::model::SgitemData>();
            data->Nnum = static_cast<uint8_t>(10 + index);
            data->Type.SensorType = FLAG_CH4_TYPE;
            snapshot.data = std::move(data);
            QElapsedTimer timer;
            timer.start();
            snapshot.lastSuccessfulReadMonotonicMs = timer.msecsSinceReference();
            return snapshot;
        },
        .setTempCorr = [&](int index, int8_t value) {
            QCOMPARE(value, 7);
            sends.append(index);
        },
        .onDataSent = [](const QString&, bool success) { QVERIFY(success); },
        .onEndSending = [&]() { ++finished; }
    };
    for (int run = 0; run < 2; ++run)
    {
        QVERIFY(workflow.startOperation(Mode::WriteTempData, {}));
        for (int tick = 0; tick < 6; ++tick)
            presenter.TickTempWrite(context);
        QCOMPARE(workflow.mode(), Mode::SendRequestData);
    }
    QCOMPARE(sends, (QVector<int>{0, 0}));
    QCOMPARE(finished, 2);
}

void DesktopUiTest::calibrationResetDrainAndConfirmationHaveSeparateLifetimes()
{
    using namespace app::workflow;
    using namespace app::presentation::presenters;
    WorkflowController workflow;
    const RangeSessionTarget target{{1}, {11}};
    QVERIFY(workflow.startOperation(Mode::ResetCalibration, target));
    ResetPresenter presenter;
    QVector<int> disconnected;
    QVector<bool> results;
    bool busIdle = false;
    int resetCount = 0;
    int releases = 0;
    ResetPresenter::ResetCalibrationContext context{
        .workflow = workflow,
        .sessionCount = 3,
        .drainTicks = 1,
        .getState = [](int) { return domain::DeviceState{}; },
        .disconnectSession = [&](int index) { disconnected.append(index); },
        .isBusIdle = [&]() { return busIdle; },
        .resetCalibration = [&](int index) {
            QCOMPARE(index, 1);
            ++resetCount;
        },
        .verifyData = [&](bool success) { results.append(success); },
        .releaseExclusiveWriteWindow = [&]() { ++releases; }
    };
    presenter.TickResetCalibration(context);
    presenter.TickResetCalibration(context);
    QCOMPARE(workflow.activeRangeProgress<CalibrationResetProgress>()->waitTicks, 1);
    presenter.TickResetCalibration(context);
    QCOMPARE(workflow.mode(), Mode::SendRequestData);
    QVERIFY(!workflow.activeRangeProgress<CalibrationResetProgress>());
    QCOMPARE(results, QVector<bool>{false});
    QCOMPARE(releases, 1);

    QVERIFY(workflow.startOperation(Mode::ResetCalibration, target));
    QCOMPARE(workflow.activeRangeProgress<CalibrationResetProgress>()->waitTicks, 0);
    presenter.TickResetCalibration(context);
    busIdle = true;
    presenter.TickResetCalibration(context);
    QCOMPARE(disconnected, (QVector<int>{0, 2, 0, 2}));
    QCOMPARE(resetCount, 1);
    QCOMPARE(workflow.mode(), Mode::WaitWriteOk);
    QVERIFY(!workflow.activeRangeProgress<CalibrationResetProgress>());
    QCOMPARE(workflow.activeRangeProgress<WriteConfirmationProgress>()->waitTicks, 0);

    WriteOperationsPresenter writes;
    WriteOperationsPresenter::SingleDeviceWriteContext verify{
        .workflow = workflow,
        .getState = [](int index) {
            Q_ASSERT(index == 1);
            domain::DeviceState state{};
            state.lastWriteResult = domain::DeviceOpResult::Success;
            return state;
        },
        .verifyData = [&](bool success) { results.append(success); },
        .releaseExclusiveWriteWindow = [&]() { ++releases; }
    };
    writes.TickWaitWriteOk(verify);
    writes.TickWaitWriteOk(verify);
    QCOMPARE(results, (QVector<bool>{false, true}));
    QCOMPARE(releases, 2);
    QVERIFY(!workflow.activeRangeProgress<WriteConfirmationProgress>());
}

QTEST_MAIN(DesktopUiTest)
#include "desktop_ui_test.moc"
