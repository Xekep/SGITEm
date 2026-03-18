#ifndef APP_UI_PRESENTERS_SETTINGS_SETTINGSPRESENTER_H
#define APP_UI_PRESENTERS_SETTINGS_SETTINGSPRESENTER_H

#include "app/presentation/namespacealiases.h"
#include <functional>
#include <QString>
#include "workflow/workflowcontroller.h"
#include "domain/sgitem.h"
#include "device/devicesession.h"

namespace app::presentation::presenters
{
class SettingsPresenter
{
public:
    struct Context
    {
        device::IDeviceSession& session;
        app::workflow::WorkflowController& workflow;
        domain::PrimarySettings& newSettings;
        domain::TempComp& newTCompSettings;
        bool& writeTempCompAfterPrimary;
        int sessionIndex = 0;
        int addr = 0;
        std::function<void(bool)> verifyData;
        std::function<void()> setResponseOk;
        std::function<void()> setResponseNoReply;
        std::function<void()> setResponseNA;
        std::function<void()> pulseTx;
        std::function<void()> applyReadResult;
        std::function<void(int)> updateProtocolStatus;
        std::function<void(const QString&)> setQueryStatus;
    };

    void Tick(Context& context) const;

private:
    static bool IsSettingsMode(app::workflow::Mode mode);
};
} // namespace app::presentation::presenters

#endif // APP_UI_PRESENTERS_SETTINGS_SETTINGSPRESENTER_H



