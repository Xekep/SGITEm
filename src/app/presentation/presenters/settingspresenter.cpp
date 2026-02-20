#include "app/presentation/presenters/settingspresenter.h"

#include "domain/sgitemdata.h"

namespace app::ui::presenters
{
namespace
{
constexpr int kWaitWriteOkMaxTicks = 400;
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

    if (context.workflow.currentMode == app::workflow::Mode::WriteSettings)
    {
        context.session.Connect(context.addr);
        context.workflow.currentMode = app::workflow::Mode::WriteSettings2;
    }
    else if (context.workflow.currentMode == app::workflow::Mode::WriteSettings2)
    {
        if (context.session.GetState().Connected)
        {
            context.session.GetData();
            context.workflow.currentMode = app::workflow::Mode::WriteData;
        }
        else
        {
            context.verifyData(false);
            context.workflow.currentMode = app::workflow::Mode::SendRequestData;
        }
    }
    else if (!context.session.GetState().Connected)
    {
        context.session.Connect(context.addr);
        if (context.addr == 0)
            context.setQueryStatus("Широковещательный опрос");
        else
            context.setQueryStatus("Подключение к датчику " + QString::number(context.addr));
        context.setResponseNA();
    }
    else if (context.workflow.currentMode == app::workflow::Mode::WriteData)
    {
        const auto state = context.session.GetState();
        if (state.Busy)
            return;

        if (state.Connected && state.NoError)
        {
            context.workflow.state.waitWriteOkTicks = 0;
            context.session.SetPrimarySettings(context.newSettings);
            context.workflow.currentMode = app::workflow::Mode::WaitWriteOk;
        }
        else
        {
            context.verifyData(false);
            context.workflow.currentMode = app::workflow::Mode::SendRequestData;
        }
    }
    else if (context.workflow.currentMode == app::workflow::Mode::WaitResponse)
    {
        const auto state = context.session.GetState();
        if (state.Busy)
            return;

        if (state.NoError)
            context.setResponseOk();
        else
            context.setResponseNoReply();
        context.updateProtocolStatus(context.sessionIndex);
        context.setQueryStatus(QString());
        context.workflow.currentMode = app::workflow::Mode::SendRequestData;
    }
    else if (context.workflow.currentMode == app::workflow::Mode::WaitWriteOk)
    {
        const auto state = context.session.GetState();
        if (state.Busy)
        {
            if (++context.workflow.state.waitWriteOkTicks > kWaitWriteOkMaxTicks)
            {
                context.writeTempCompAfterPrimary = false;
                context.verifyData(false);
                context.workflow.state.waitWriteOkTicks = 0;
                context.workflow.currentMode = app::workflow::Mode::SendRequestData;
            }
            return;
        }

        context.workflow.state.waitWriteOkTicks = 0;
        if (state.lastWriteResult == domain::DeviceOpResult::Success)
        {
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
                    context.workflow.state.waitWriteOkTicks = 0;
                    context.session.SetTempComp(context.newTCompSettings);
                    context.setQueryStatus("Запись ТК датчику " + QString::number(context.addr));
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
    else if (context.workflow.currentMode == app::workflow::Mode::SendRequestData)
    {
        context.session.GetData();
        context.workflow.currentMode = app::workflow::Mode::WaitResponse;
        if (context.addr == 0)
            context.setQueryStatus("Широковещательный опрос");
        else
            context.setQueryStatus("Запрос отправлен к датчику " + QString::number(context.addr));
        context.setResponseNA();
    }
}
} // namespace app::ui::presenters


