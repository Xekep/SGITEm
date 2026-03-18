#include "app/presentation/controllers/primarysettingscoordinator.h"

namespace app::presentation::controllers
{
bool PrimarySettingsCoordinator::HandleWrite(const WriteContext& context) const
{
    if (context.feature == nullptr || !context.verifySettings || !context.makeWriteContext)
        return false;

    const bool settingsTableOk = context.verifySettings();
    auto presenterContext = context.makeWriteContext(context.textAtRow);
    app::features::primarysettings::PrimarySettingsFeature::SettingsWriteContext writeContext{
        settingsTableOk,
        presenterContext};

    const auto writeResult = context.feature->BuildSettingsWriteResult(writeContext);
    if (!writeResult.has_value())
    {
        if (context.onVerifyData)
            context.onVerifyData(false);
        return false;
    }

    if (context.onWriteResult)
        context.onWriteResult(*writeResult);
    if (context.enqueueWriteSettings)
        context.enqueueWriteSettings();
    return true;
}

bool PrimarySettingsCoordinator::HandleRead(const ReadContext& context) const
{
    if (context.feature == nullptr || !context.makeReadContext)
        return false;

    app::features::primarysettings::PrimarySettingsFeature::ReadContext readContext{
        context.snapshot,
        context.makeReadContext(context.snapshot.isDeprecatedProtocol)};
    const auto readResult = context.feature->BuildReadResult(readContext);
    if (!readResult.has_value())
        return false;

    if (context.onReadResult)
        context.onReadResult(*readResult);
    if (context.onFinalizeRead)
        context.onFinalizeRead();
    return true;
}

void PrimarySettingsCoordinator::FinalizeRead(const FinalizeReadContext& context) const
{
    if (context.syncUnifiedFromLegacy)
        context.syncUnifiedFromLegacy();
    if (context.verifyTempComp)
        context.verifyTempComp();
    if (context.refreshWriteAvailability)
        context.refreshWriteAvailability();
}
} // namespace app::presentation::controllers


