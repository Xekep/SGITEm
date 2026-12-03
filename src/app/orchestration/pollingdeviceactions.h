#ifndef APP_ORCHESTRATION_POLLINGDEVICEACTIONS_H
#define APP_ORCHESTRATION_POLLINGDEVICEACTIONS_H

#include <functional>
#include <optional>

#include <QPoint>
#include <QString>
#include <QVector>

#include "app/features/pollingtabsfeature.h"

namespace app::orchestration
{
class DeviceSessionManager;

class PollingDeviceActions
{
public:
    /// @brief Аргументы контекстного меню таблицы рабочего режима.
    struct WorkContextMenuArgs
    {
        int row = -1;
        int pollBaseAddress = 0;
        int workDeviceCount = 0;
        QTableWidget* table = nullptr;
        QPoint pos;
        QWidget* parent = nullptr;
        const QVector<int>* excludedRows = nullptr;
        DeviceSessionManager* deviceSessionManager = nullptr;
        std::function<std::optional<int>(int)> activePollingRowForAbsoluteAddr;
        std::function<void(int, const QString&, bool)> emitDataSent;
        std::function<bool(const QString&)> hasAccess;
        std::function<void(app::workflow::Mode, app::workflow::RangeSessionTarget)> enqueueLoading;
        std::function<void(uint)> onResetDevice;
        std::function<void()> onDiscovery;
    };

    /// @brief Аргументы контекстного меню таблицы градуировки.
    struct CalibrationContextMenuArgs
    {
        int row = -1;
        int pollBaseAddress = 0;
        int workDeviceCount = 0;
        int currentGasMix = 0;
        int gasMix2Value = 0;
        int gasMix3Value = 0;
        int coSensorTypeFlag = 0;
        QTableWidget* table = nullptr;
        QPoint pos;
        QWidget* parent = nullptr;
        const QVector<int>* excludedRows = nullptr;
        DeviceSessionManager* deviceSessionManager = nullptr;
        std::function<std::optional<int>(int)> activePollingRowForAbsoluteAddr;
        std::function<void(int, const QString&, bool)> emitDataSent;
        std::function<bool(const QString&)> hasAccess;
        std::function<void(app::workflow::Mode, app::workflow::RangeSessionTarget)> enqueueLoading;
        std::function<void()> onCalibrateCurrentPgs;
        std::function<void(uint)> onResetCalibration;
        std::function<void(uint)> onResetDevice;
        std::function<void()> onDiscovery;
    };

    void ShowWorkContextMenu(const WorkContextMenuArgs& args);
    void ShowCalibrationContextMenu(const CalibrationContextMenuArgs& args);
    app::features::PollingTabsFeature& Views() { return pollingTabsFeature_; }

private:
    void ShowTemperatureCompensationChart(DeviceSessionManager& manager, int baseAddr, QWidget* parent, int row);

    app::features::PollingTabsFeature pollingTabsFeature_;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_POLLINGDEVICEACTIONS_H
