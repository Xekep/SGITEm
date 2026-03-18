#ifndef APP_FEATURES_APPSHUTDOWNFEATURE_H
#define APP_FEATURES_APPSHUTDOWNFEATURE_H

#include <memory>
#include <vector>

class QTimer;

namespace device
{
class DeviceBackend;
class IDeviceSession;
}

namespace app::presentation::controllers
{
class OperationQueueController;
}

namespace app::features
{
class PollingStatusFeature;
namespace devicewindows
{
class DeviceWindowsFeature;
}

class AppShutdownFeature
{
public:
    struct Context
    {
        QTimer* pollTimer = nullptr;
        app::features::PollingStatusFeature* pollingStatusFeature = nullptr;
        app::presentation::controllers::OperationQueueController* operationQueue = nullptr;
        app::features::devicewindows::DeviceWindowsFeature* deviceWindowsFeature = nullptr;
        std::vector<std::unique_ptr<device::IDeviceSession>>* sessions = nullptr;
        device::DeviceBackend* deviceBackend = nullptr;
    };

    void Shutdown(const Context& context) const;
};
} // namespace app::features

#endif // APP_FEATURES_APPSHUTDOWNFEATURE_H
