#ifndef APP_ORCHESTRATION_POLLINGRESPONSEORCHESTRATOR_H
#define APP_ORCHESTRATION_POLLINGRESPONSEORCHESTRATOR_H

#include <functional>

#include <QString>
#include <QVector>

class QTableWidget;
class QWidget;

namespace protocol::model
{
struct SgitemData;
}

namespace device
{
struct DeviceCapabilities;
}

namespace app::features
{
class PollingSignalFeature;
class PollingStatusFeature;
class PollingTabsFeature;
class PollingVisualsFeature;
}

namespace app::presentation::controllers
{
class StatusBarCoordinator;
}

namespace app::presentation::polling
{
class PollViewPresenter;
}

namespace app::orchestration
{
class PollingResponseOrchestrator
{
public:
    PollingResponseOrchestrator(app::presentation::polling::PollViewPresenter& viewPresenter,
                                app::features::PollingTabsFeature& tabsFeature,
                                app::features::PollingVisualsFeature& visualsFeature,
                                app::features::PollingSignalFeature& signalFeature,
                                app::features::PollingStatusFeature& statusFeature);

    struct SuccessArgs
    {
        int tabIndex = 0;
        int workTabIndex = 0;
        int calibrationTabIndex = 0;
        int baseAddr = 0;
        int index = 0;
        int activePollDeviceCount = 0;
        bool hasTempCompAccess = false;
        bool tempCompTableOk = true;
        bool deprecatedProtocol = false;
        bool portOpen = false;
        QWidget* parent = nullptr;
        QTableWidget* activeTable = nullptr;
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
        QString protocolName;
        const protocol::model::SgitemData& data;
        const device::DeviceCapabilities& capabilities;
        const QVector<int>* excluded = nullptr;
        app::presentation::controllers::StatusBarCoordinator* statusBarCoordinator = nullptr;
        std::function<void(int absoluteAddr, int row, bool noReply, bool deprecatedProtocol)> cacheRowState;
        std::function<void(QTableWidget*)> redrawPollingRows;
    };

    struct TransientNoReplyArgs
    {
        int baseAddr = 0;
        int index = 0;
        int activePollDeviceCount = 0;
        QTableWidget* activeTable = nullptr;
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
        const QVector<int>* excluded = nullptr;
        app::presentation::controllers::StatusBarCoordinator* statusBarCoordinator = nullptr;
        std::function<void(QTableWidget*)> redrawPollingRows;
    };

    struct NoReplyArgs
    {
        int baseAddr = 0;
        int index = 0;
        int activePollDeviceCount = 0;
        QTableWidget* activeTable = nullptr;
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
        const QVector<int>* excluded = nullptr;
        app::presentation::controllers::StatusBarCoordinator* statusBarCoordinator = nullptr;
        std::function<void(int absoluteAddr, int row, bool noReply, bool deprecatedProtocol)> cacheRowState;
        std::function<void(QTableWidget*)> redrawPollingRows;
    };

    struct AfterResponseArgs
    {
        bool isCalibrationTab = false;
        std::function<void()> onCalibrationRefresh;
    };

    void HandleSuccess(const SuccessArgs& context);
    void HandleTransientNoReply(const TransientNoReplyArgs& context);
    void HandleNoReply(const NoReplyArgs& context);
    void HandleAfterResponse(const AfterResponseArgs& context);

private:
    static const QVector<int>& EmptyExcluded();

private:
    app::presentation::polling::PollViewPresenter& viewPresenter_;
    app::features::PollingTabsFeature& tabsFeature_;
    app::features::PollingVisualsFeature& visualsFeature_;
    app::features::PollingSignalFeature& signalFeature_;
    app::features::PollingStatusFeature& statusFeature_;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_POLLINGRESPONSEORCHESTRATOR_H
