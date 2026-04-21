#include "app/presentation/presenters/settings/settingspresenter.h"

#include "protocol/model/sgitempayload.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include "app/core/utf8text.h"

namespace app::presentation::settings
{
namespace
{
constexpr int kWaitWriteOkMaxTicks = 400;
constexpr int kSettingsConnectWaitTicks = 80;
constexpr qint64 kFreshSettingsSnapshotMaxAgeMs = 150;

qint64 monotonicNowMs()
{
    QElapsedTimer timer;
    timer.start();
    return timer.msecsSinceReference();
}

bool isFreshSettingsSnapshot(const device::DeviceSnapshot& snapshot, int targetAddr, qint64 nowMs)
{
    if (!snapshot.state.Connected || snapshot.state.Busy || !snapshot.state.NoError || snapshot.data == nullptr)
        return false;
    if (snapshot.lastSuccessfulReadMonotonicMs <= 0)
        return false;
    if (targetAddr <= 0 || snapshot.data->Nnum != targetAddr)
        return false;
    return (nowMs - snapshot.lastSuccessfulReadMonotonicMs) <= kFreshSettingsSnapshotMaxAgeMs;
}

bool networkAddrChanged(const domain::PrimarySettings& settings, int currentAddr)
{
    return currentAddr > 0 &&
           settings.Nnum != 0 &&
           settings.Nnum != currentAddr;
}

QString makePrimaryExchangeStatusText(int addr, const QString& colorHex, const QString& suffix)
{
    const QString target = (addr == 0)
        ? app::core::utf8::u8s(u8"Широковещательный запрос")
        : app::core::utf8::u8s(u8"Запрос к датчику %1").arg(addr);
    return QString("<span style=\"color:%1; font-weight:600;\">%2: %3</span>")
        .arg(colorHex, target, suffix);
}

}

bool SettingsPresenter::IsSettingsMode(app::workflow::Mode mode)
{
    switch (mode)
    {
    case app::workflow::Mode::WriteSettings:
    case app::workflow::Mode::WriteSettings2:
    case app::workflow::Mode::WriteData:
    case app::workflow::Mode::WaitResponse:
    case app::workflow::Mode::WaitWriteOk:
    case app::workflow::Mode::SendRequestData:
        return true;
    default:
        return false;
    }
}

void SettingsPresenter::Tick(Context& context) const
{
    if (!IsSettingsMode(context.workflow.currentMode))
        context.workflow.currentMode = app::workflow::Mode::SendRequestData;

    if (context.addr < 0 &&
        context.workflow.currentMode != app::workflow::Mode::WriteSettings &&
        context.workflow.currentMode != app::workflow::Mode::WriteSettings2 &&
        context.workflow.currentMode != app::workflow::Mode::WriteData &&
        context.workflow.currentMode != app::workflow::Mode::WaitWriteOk)
    {
        const auto state = context.session.GetState();
        if (state.Busy || state.Connected)
            context.session.Disconnect();
        context.setResponseNA();
        context.setQueryStatus(
            app::core::utf8::u8s(u8"<span style=\"color:#6b7280; font-weight:600;\">Выберите сетевой адрес датчика</span>"));
        context.workflow.currentMode = app::workflow::Mode::SendRequestData;
        return;
    }

    if (context.workflow.currentMode == app::workflow::Mode::WriteSettings)
    {
        context.workflow.state.settingsWritePrepRetries = 0;
        context.workflow.resetWaitConnectState();
        if (context.pulseTx)
            context.pulseTx();
        context.session.Connect(context.addr);
        context.setQueryStatus(makePrimaryExchangeStatusText(
            context.addr,
            "#b26a00",
            app::core::utf8::u8s(u8"подключение")));
        context.workflow.currentMode = app::workflow::Mode::WriteSettings2;
    }
    else if (context.workflow.currentMode == app::workflow::Mode::WriteSettings2)
    {
        const auto state = context.session.GetState();
        if (state.Busy)
        {
            if (++context.workflow.state.waitConnectTicks > kSettingsConnectWaitTicks)
            {
                context.workflow.resetWaitConnectState();
                context.verifyData(false);
                context.workflow.currentMode = app::workflow::Mode::SendRequestData;
            }
            return;
        }

        context.workflow.resetWaitConnectState();
        if (state.Connected)
        {
            const auto snapshot = context.session.Snapshot();
            if (isFreshSettingsSnapshot(snapshot, context.addr, monotonicNowMs()))
            {
                context.workflow.state.settingsWritePrepRetries = 0;
                context.workflow.resetWaitWriteState();
                if (context.pulseTx)
                    context.pulseTx();
                context.session.SetPrimarySettings(context.newSettings);
                context.workflow.currentMode = app::workflow::Mode::WaitWriteOk;
                return;
            }

            context.setQueryStatus(makePrimaryExchangeStatusText(
                context.addr,
                "#1b8f3a",
                app::core::utf8::u8s(u8"подключен")));
            if (context.pulseTx)
                context.pulseTx();
            context.session.GetData();
            context.workflow.currentMode = app::workflow::Mode::WriteData;
        }
        else if (context.workflow.state.settingsWritePrepRetries < 1)
        {
            ++context.workflow.state.settingsWritePrepRetries;
            if (context.pulseTx)
                context.pulseTx();
            context.setQueryStatus(makePrimaryExchangeStatusText(
                context.addr,
                "#b26a00",
                app::core::utf8::u8s(u8"уточнение протокола")));
            context.session.GetData();
            context.workflow.currentMode = app::workflow::Mode::WriteData;
        }
        else
        {
            context.workflow.state.settingsWritePrepRetries = 0;
            context.verifyData(false);
            context.workflow.currentMode = app::workflow::Mode::SendRequestData;
        }
    }
    else if (context.workflow.currentMode == app::workflow::Mode::WriteData)
    {
        const auto state = context.session.GetState();
        if (state.Busy)
        {
            if (++context.workflow.state.waitConnectTicks > kSettingsConnectWaitTicks)
            {
                context.workflow.resetWaitConnectState();
                context.workflow.state.settingsWritePrepRetries = 0;
                context.writeTempCompAfterPrimary = false;
                context.verifyData(false);
                context.workflow.currentMode = app::workflow::Mode::SendRequestData;
            }
            return;
        }

        context.workflow.resetWaitConnectState();
        if (state.Connected && state.NoError)
        {
            context.workflow.state.settingsWritePrepRetries = 0;
            context.workflow.resetWaitWriteState();
            if (context.pulseTx)
                context.pulseTx();
            context.session.SetPrimarySettings(context.newSettings);
            context.workflow.currentMode = app::workflow::Mode::WaitWriteOk;
        }
        else if (state.Connected && context.workflow.state.settingsWritePrepRetries < 1)
        {
            ++context.workflow.state.settingsWritePrepRetries;
            if (context.pulseTx)
                context.pulseTx();
            context.session.GetData();
        }
        else
        {
            context.workflow.state.settingsWritePrepRetries = 0;
            context.verifyData(false);
            context.workflow.currentMode = app::workflow::Mode::SendRequestData;
        }
    }
    else if (context.workflow.currentMode == app::workflow::Mode::WaitWriteOk)
    {
        const auto state = context.session.GetState();
        const bool netAddrChanged = networkAddrChanged(context.newSettings, context.addr);
        if (state.Busy)
        {
            if (++context.workflow.state.waitWriteOkTicks > kWaitWriteOkMaxTicks)
            {
                context.writeTempCompAfterPrimary = false;
                context.verifyData(false);
                context.workflow.resetWaitWriteState();
                context.workflow.currentMode = app::workflow::Mode::SendRequestData;
            }
            return;
        }

        if (state.lastWriteResult == domain::DeviceOpResult::Unknown &&
            context.workflow.state.waitWriteOkTicks < 3)
        {
            ++context.workflow.state.waitWriteOkTicks;
            return;
        }

        context.workflow.resetWaitWriteState();
        context.workflow.state.settingsWritePrepRetries = 0;
        if (state.lastWriteResult == domain::DeviceOpResult::Success)
        {
            if (netAddrChanged)
            {
                context.writeTempCompAfterPrimary = false;
                context.session.Disconnect();
            }

            if (context.writeTempCompAfterPrimary)
            {
                const auto snapshot = context.session.Snapshot();
                const auto& caps = snapshot.capabilities;
                const auto& data = snapshot.data;
                const bool canWriteTempComp = caps.supportsTempCompWrite &&
                                              data != nullptr &&
                                              data->Type.SensorType == FLAG_CH4_TYPE;
                context.writeTempCompAfterPrimary = false;
                if (canWriteTempComp)
                {
                    context.workflow.resetWaitWriteState();
                    if (context.pulseTx)
                        context.pulseTx();
                    context.session.SetTempComp(context.newTCompSettings);
                    context.setQueryStatus(app::core::utf8::u8s(u8"Запись ТК датчику %1").arg(context.addr));
                    context.setResponseNA();
                    context.workflow.currentMode = app::workflow::Mode::WaitWriteOk;
                    return;
                }
            }
            context.verifyData(true);
        }
        else
        {
            context.writeTempCompAfterPrimary = false;
            context.verifyData(false);
        }
        context.workflow.currentMode = app::workflow::Mode::SendRequestData;
    }
    else if (!context.session.GetState().Connected)
    {
        const auto state = context.session.GetState();
        if (state.Busy)
            return;

        if (context.pulseTx)
            context.pulseTx();
        context.session.Connect(context.addr);
        context.setQueryStatus(makePrimaryExchangeStatusText(
            context.addr,
            "#b26a00",
            app::core::utf8::u8s(u8"подключение")));
        context.setResponseNA();
    }
    else if (context.workflow.currentMode == app::workflow::Mode::WaitResponse)
    {
        const auto state = context.session.GetState();
        if (state.Busy)
        {
            if (++context.workflow.state.waitConnectTicks > kSettingsConnectWaitTicks)
            {
                context.workflow.resetWaitConnectState();
                context.setResponseNoReply();
                context.setQueryStatus(makePrimaryExchangeStatusText(
                    context.addr,
                    "#b26a00",
                    app::core::utf8::u8s(u8"подключение")));
                context.updateProtocolStatus(context.sessionIndex);
                context.workflow.currentMode = app::workflow::Mode::SendRequestData;
            }
            return;
        }

        context.workflow.resetWaitConnectState();
        if (state.NoError)
        {
            context.setResponseOk();
            if (context.applyReadResult)
                context.applyReadResult();
            context.setQueryStatus(makePrimaryExchangeStatusText(context.addr, "#1b8f3a", app::core::utf8::u8s(u8"подключен")));
        }
        else
        {
            context.setResponseNoReply();
            context.setQueryStatus(makePrimaryExchangeStatusText(context.addr, "#b26a00", app::core::utf8::u8s(u8"подключение")));
        }
        context.updateProtocolStatus(context.sessionIndex);
        context.workflow.currentMode = app::workflow::Mode::SendRequestData;
    }
    else if (context.workflow.currentMode == app::workflow::Mode::SendRequestData)
    {
        if (context.pulseTx)
            context.pulseTx();
        context.session.GetData();
        context.workflow.currentMode = app::workflow::Mode::WaitResponse;
        context.setResponseNA();
    }
}
} // namespace app::presentation::settings



