#ifndef APP_UI_CONTROLLERS_PRIMARYSETTINGSCOORDINATOR_H
#define APP_UI_CONTROLLERS_PRIMARYSETTINGSCOORDINATOR_H

#include "app/presentation/namespacealiases.h"
#include <functional>

#include "app/features/primarysettings/primarysettingsfeature.h"
#include "device/devicesession.h"

namespace app::presentation::controllers
{
class PrimarySettingsCoordinator
{
public:
    struct WriteContext
    {
        app::features::primarysettings::PrimarySettingsFeature* feature = nullptr;
        std::function<bool()> verifySettings;
        std::function<QString(int)> textAtRow;
        std::function<app::ui::presenters::SettingsWritePresenter::Context(
            const std::function<QString(int)>&)> makeWriteContext;
        std::function<void(const app::features::primarysettings::PrimarySettingsFeature::WriteResult&)>
            onWriteResult;
        std::function<void(bool)> onVerifyData;
        std::function<void()> enqueueWriteSettings;
    };

    struct ReadContext
    {
        app::features::primarysettings::PrimarySettingsFeature* feature = nullptr;
        device::DeviceSnapshot snapshot;
        std::function<app::ui::presenters::SettingsReadPresenter::Context(bool)>
            makeReadContext;
        std::function<void(const app::features::primarysettings::PrimarySettingsFeature::ReadResult&)>
            onReadResult;
        std::function<void()> onFinalizeRead;
    };

    struct FinalizeReadContext
    {
        std::function<void()> syncUnifiedFromLegacy;
        std::function<void()> verifyTempComp;
        std::function<void()> refreshWriteAvailability;
    };

    bool HandleWrite(const WriteContext& context) const;
    bool HandleRead(const ReadContext& context) const;
    void FinalizeRead(const FinalizeReadContext& context) const;
};
} // namespace app::presentation::controllers

#endif // APP_UI_CONTROLLERS_PRIMARYSETTINGSCOORDINATOR_H



