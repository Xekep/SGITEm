#include "app/features/portlifecyclefeature.h"

#include <QAction>
#include <QMessageBox>
#include <QTabWidget>

#include "app/orchestration/devicesessionmanager.h"
#include "app/orchestration/pollingorchestrator.h"
#include "app/features/polldriverfeature.h"
#include "app/presentation/controllers/operationqueuecontroller.h"
#include "app/presentation/controllers/statusbarcoordinator.h"
#include "workflow/workflowcontroller.h"
#include "app/core/utf8text.h"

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
        context.actionStart->setText(app::core::utf8::u8s(u8"Стоп"));
    }
    if (context.actionResetDevices != nullptr)
        context.actionResetDevices->setVisible(true);
    if (context.actionSettings != nullptr)
        context.actionSettings->setEnabled(false);
    if (context.actionLicenseKey != nullptr)
        context.actionLicenseKey->setEnabled(false);
    if (context.statusBarCoordinator != nullptr)
        context.statusBarCoordinator->SetPort(context.portName);
    if (context.pollingOrchestrator != nullptr)
        context.pollingOrchestrator->ResetForPortStarted();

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
        context.actionStart->setText(app::core::utf8::u8s(u8"Пуск"));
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
    if (context.pollingOrchestrator != nullptr)
        context.pollingOrchestrator->ResetForPortStopped();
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
        if (context.deviceSessionManager == nullptr || !context.deviceSessionManager->OpenPort(context.portName))
        {
            if (context.actionStart != nullptr)
                context.actionStart->setChecked(false);
            if (context.pollingOrchestrator != nullptr)
                context.pollingOrchestrator->ResetForPortStopped();
            if (context.statusBarCoordinator != nullptr)
                context.statusBarCoordinator->SetQuery(app::core::utf8::u8s(u8"Ошибка открытия порта"));
            if (context.showOpenPortError)
                context.showOpenPortError(app::core::utf8::u8s(u8"Ошибка открытия порта"));
            return;
        }

        ResetBroadcastResetState(context);
        if (context.applySignalStatsSettings)
            context.applySignalStatsSettings();

        context.deviceSessionManager->OpenAllProtocols(false, context.legacyProtocolEnabled);

        if (context.workflow != nullptr)
            context.workflow->currentMode = app::workflow::Mode::SendRequestData;
        if (context.pollingOrchestrator != nullptr)
            context.pollingOrchestrator->ResetCadence();

        ResetUiForStartedState(context);
        return;
    }

    ResetBroadcastResetState(context);
    if (context.resetRangeWriteBatchState)
        context.resetRangeWriteBatchState();

    if (context.deviceSessionManager != nullptr)
        context.deviceSessionManager->CloseAllProtocols();

    ResetUiForStoppedState(context);

    if (context.deviceSessionManager != nullptr)
        context.deviceSessionManager->ClosePort();
}

void PortLifecycleFeature::TryAutoReconnect(const Context& context)
{
    if (context.actionStart == nullptr || !context.actionStart->isChecked())
        return;
    if (context.deviceSessionManager == nullptr)
        return;

    if (context.deviceSessionManager->IsPortOpen())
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

    if (!context.deviceSessionManager->OpenPort(context.portName))
    {
        if (context.statusBarCoordinator != nullptr)
            context.statusBarCoordinator->SetQuery(app::core::utf8::u8s(u8"Ожидание COM-порта ") + context.portName);
        return;
    }

    context.deviceSessionManager->OpenAllProtocols(false, context.legacyProtocolEnabled);
    context.deviceSessionManager->DisconnectAll();

    if (context.workflow != nullptr)
        context.workflow->currentMode = app::workflow::Mode::SendRequestData;
    if (context.pollingOrchestrator != nullptr)
        context.pollingOrchestrator->ResetCadence();
    if (context.statusBarCoordinator != nullptr)
        context.statusBarCoordinator->SetQuery(app::core::utf8::u8s(u8"COM-порт восстановлен: ") + context.portName);
}
} // namespace app::features
