#ifndef APP_FEATURES_APPSHUTDOWNFEATURE_H
#define APP_FEATURES_APPSHUTDOWNFEATURE_H

#include <functional>

class QTimer;

namespace app::orchestration
{
class DeviceSessionManager;
}

namespace app::presentation::controllers
{
class OperationQueueController;
}

namespace app::features
{
class PollingStatusFeature;

class AppShutdownFeature
{
public:
    struct Context
    {
        QTimer* pollTimer = nullptr;
        app::features::PollingStatusFeature* pollingStatusFeature = nullptr;
        app::presentation::controllers::OperationQueueController* operationQueue = nullptr;
        app::orchestration::DeviceSessionManager* deviceSessionManager = nullptr;
        std::function<void()> closeDeviceWindows;
    };

    void Shutdown(const Context& context) const;
};
} // namespace app::features

#endif // APP_FEATURES_APPSHUTDOWNFEATURE_H
