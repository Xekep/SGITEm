#include "app/features/portlifecyclefeature.h"

#include <QAction>
#include <QMessageBox>
#include <QTabWidget>

#include "device/devicebackend.h"
#include "device/devicesession.h"
#include "app/features/pollingsignalfeature.h"
#include "app/features/pollingstatusfeature.h"
#include "app/features/pollingvisualsfeature.h"
#include "app/features/polldriverfeature.h"
#include "app/features/rangewritefeature.h"
#include "app/presentation/controllers/operationqueuecontroller.h"
#include "app/presentation/controllers/statusbarcoordinator.h"
#include "app/presentation/controllers/polling/pollcadencecontroller.h"
#include "workflow/workflowcontroller.h"

namespace app::features
{
void PortLifecycleFeature::ResetBroadcastResetState(const Context& context) const
{
    if (context.pollDriverFeature != nullptr)
        context.pollDriverFeature->ResetBroadcastResetState();
}

void PortLifecycleFeature::ResetUiForStartedState(const Context& context) const
{
    if (context.actionStart != nullptr)
    {
        context.actionStart->setText(QObject::tr("Стоп"));
        context.actionStart->setToolTip(QObject::tr("Остановить обмен и закрыть COM-порт"));
        context.actionStart->setStatusTip(QObject::tr("Остановить обмен и закрыть COM-порт"));
    }
    if (context.actionResetDevices != nullptr)
        context.actionResetDevices->setVisible(true);
    if (context.actionSettings != nullptr)
        context.actionSettings->setEnabled(false);
    if (context.actionLicenseKey != nullptr)
        context.actionLicenseKey->setEnabled(false);
    if (context.statusBarCoordinator != nullptr)
        context.statusBarCoordinator->SetPort(context.portName);
    if (context.pollingStatusFeature != nullptr)
    {
        context.pollingStatusFeature->SetIoVisible(true);
        context.pollingStatusFeature->ResetIoIndicators();
        context.pollingStatusFeature->ResetPollingStats();
    }
    if (context.pollingSignalFeature != nullptr)
    {
        context.pollingSignalFeature->ResetStats();
        context.pollingSignalFeature->ResetScheduling();
    }
    if (context.pollingVisualsFeature != nullptr)
    {
        context.pollingVisualsFeature->ClearAllNoReply();
        context.pollingVisualsFeature->ClearAllStale();
        context.pollingVisualsFeature->ClearAllPreserved();
    }

    if (context.settingsAddressCurrent != nullptr)
        *context.settingsAddressCurrent = context.defaultSettingsAddress;
    if (context.pollDeviceCountCurrent != nullptr)
        *context.pollDeviceCountCurrent = context.defaultPollDeviceCount;
    if (context.pollBaseAddressCurrent != nullptr)
        *context.pollBaseAddressCurrent = context.defaultPollBaseAddress;

    if (context.tabWidget != nullptr)
    {
        context.tabWidget->setCurrentIndex(context.settingsTabIndex);
        context.tabWidget->setVisible(true);
    }
    if (context.workToolbarContainer != nullptr)
        context.workToolbarContainer->setVisible(false);
    if (context.calibrationToolbarContainer != nullptr)
        context.calibrationToolbarContainer->setVisible(false);

    if (context.refreshSignalCellsForCurrentRange)
        context.refreshSignalCellsForCurrentRange();
    if (context.refreshAddressControlPanel)
        context.refreshAddressControlPanel();
    if (context.refreshActionButtonsState)
        context.refreshActionButtonsState();
}

void PortLifecycleFeature::ResetUiForStoppedState(const Context& context) const
{
    if (context.actionStart != nullptr)
    {
        context.actionStart->setText(QObject::tr("Пуск"));
        context.actionStart->setToolTip(QObject::tr("Открыть COM-порт и начать обмен с датчиками"));
        context.actionStart->setStatusTip(QObject::tr("Открыть COM-порт и начать обмен с датчиками"));
    }
    if (context.actionResetDevices != nullptr)
        context.actionResetDevices->setVisible(false);
    if (context.actionSettings != nullptr)
        context.actionSettings->setEnabled(true);
    if (context.actionLicenseKey != nullptr)
        context.actionLicenseKey->setEnabled(true);
    if (context.tabWidget != nullptr)
        context.tabWidget->setVisible(false);

    if (context.statusBarCoordinator != nullptr)
    {
        context.statusBarCoordinator->ClearPort();
        context.statusBarCoordinator->ClearAll();
    }
    if (context.pollingStatusFeature != nullptr)
    {
        context.pollingStatusFeature->SetIoVisible(false);
        context.pollingStatusFeature->ResetPollingStats();
        context.pollingStatusFeature->ResetIoIndicators();
    }
    if (context.pollCadenceController != nullptr)
        context.pollCadenceController->Reset();
    if (context.pollingSignalFeature != nullptr)
    {
        context.pollingSignalFeature->ResetStats();
        context.pollingSignalFeature->ResetScheduling();
    }
    if (context.pollingVisualsFeature != nullptr)
    {
        context.pollingVisualsFeature->ClearAllNoReply();
        context.pollingVisualsFeature->ClearAllStale();
        context.pollingVisualsFeature->ClearAllPreserved();
    }
    if (context.refreshSignalCellsForCurrentRange)
        context.refreshSignalCellsForCurrentRange();
    if (context.releaseExclusiveWriteWindow)
        context.releaseExclusiveWriteWindow();
    if (context.refreshActionButtonsState)
        context.refreshActionButtonsState();
}

void PortLifecycleFeature::HandleStartStop(const Context& context)
{
    if (context.operationQueue != nullptr)
        context.operationQueue->Clear();
    autoReconnectTicksLeft_ = 0;

    if (context.startRequested)
    {
        if (context.deviceBackend == nullptr || !context.deviceBackend->OpenPort(context.portName))
        {
            if (context.actionStart != nullptr)
                context.actionStart->setChecked(false);
            if (context.pollingStatusFeature != nullptr)
                context.pollingStatusFeature->SetIoVisible(false);
            if (context.statusBarCoordinator != nullptr)
                context.statusBarCoordinator->SetQuery(QObject::tr("Ошибка открытия порта"));
            if (context.showOpenPortError)
                context.showOpenPortError(QObject::tr("Ошибка открытия порта"));
            return;
        }

        ResetBroadcastResetState(context);
        if (context.applySignalStatsSettings)
            context.applySignalStatsSettings();

        if (context.sessions != nullptr)
        {
            for (auto& session : *context.sessions)
            {
                session->OpenProtocol(false);
                session->SetLegacyFallbackEnabled(context.legacyProtocolEnabled);
            }
        }

        if (context.workflow != nullptr)
            context.workflow->currentMode = app::workflow::Mode::SendRequestData;
        if (context.pollCadenceController != nullptr)
            context.pollCadenceController->Reset();

        ResetUiForStartedState(context);
        return;
    }

    ResetBroadcastResetState(context);
    if (context.rangeWriteFeature != nullptr && context.workflow != nullptr)
        context.rangeWriteFeature->ResetBatchState(*context.workflow);

    if (context.sessions != nullptr)
    {
        for (auto& session : *context.sessions)
            session->CloseProtocol();
    }

    ResetUiForStoppedState(context);

    if (context.deviceBackend != nullptr)
        context.deviceBackend->ClosePort();
}

void PortLifecycleFeature::TryAutoReconnect(const Context& context)
{
    if (context.actionStart == nullptr || !context.actionStart->isChecked())
        return;
    if (context.deviceBackend == nullptr)
        return;

    if (context.deviceBackend->IsPortOpen())
    {
        autoReconnectTicksLeft_ = 0;
        return;
    }

    if (autoReconnectTicksLeft_ > 0)
    {
        --autoReconnectTicksLeft_;
        return;
    }
    autoReconnectTicksLeft_ = context.autoReconnectIntervalTicks;

    if (!context.deviceBackend->OpenPort(context.portName))
    {
        if (context.statusBarCoordinator != nullptr)
            context.statusBarCoordinator->SetQuery(QObject::tr("Ожидание COM-порта ") + context.portName);
        return;
    }

    if (context.sessions != nullptr)
    {
        for (auto& session : *context.sessions)
        {
            session->OpenProtocol(false);
            session->SetLegacyFallbackEnabled(context.legacyProtocolEnabled);
            session->Disconnect();
        }
    }

    if (context.workflow != nullptr)
        context.workflow->currentMode = app::workflow::Mode::SendRequestData;
    if (context.pollCadenceController != nullptr)
        context.pollCadenceController->Reset();
    if (context.statusBarCoordinator != nullptr)
        context.statusBarCoordinator->SetQuery(QObject::tr("COM-порт восстановлен: ") + context.portName);
}
} // namespace app::features
