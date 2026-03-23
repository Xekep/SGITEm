#include "app/features/appshutdownfeature.h"

#include <QTimer>

#include "app/orchestration/devicesessionmanager.h"
#include "app/features/devicewindows/devicewindowsfeature.h"
#include "app/features/pollingstatusfeature.h"
#include "app/presentation/controllers/operationqueuecontroller.h"
namespace app::features
{
void AppShutdownFeature::Shutdown(const Context& context) const
{
    if (context.pollTimer != nullptr)
        context.pollTimer->stop();

    if (context.pollingStatusFeature != nullptr)
        context.pollingStatusFeature->ResetIoIndicators();

    if (context.operationQueue != nullptr)
        context.operationQueue->Clear();

    if (context.deviceWindowsFeature != nullptr)
        context.deviceWindowsFeature->CloseAll();

    if (context.deviceSessionManager != nullptr)
        context.deviceSessionManager->Shutdown();
}
} // namespace app::features
