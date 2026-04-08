#ifndef APP_FEATURES_MAINWINDOWBOOTSTRAPFEATURE_H
#define APP_FEATURES_MAINWINDOWBOOTSTRAPFEATURE_H

#include <functional>

#include <QSize>
#include <QString>
#include <QStringList>

class QAction;
class QStatusBar;
class QTabWidget;
class QTableWidget;
class QToolBar;
class QWidget;

namespace app::presentation::controllers
{
class StatusBarCoordinator;
}

namespace app::features
{
class PollingSignalFeature;
class PollingStatusFeature;

class MainWindowBootstrapFeature
{
public:
    struct TablesContext
    {
        QTableWidget* workModeTableWidget = nullptr;
        QTableWidget* calibrationTableWidget = nullptr;
        QTableWidget* methaneTableWidget = nullptr;
        QTableWidget* carbonMonoxideTableWidget = nullptr;
        app::features::PollingSignalFeature* pollingSignalFeature = nullptr;
        int workDeviceCount = 0;
        int calibrationDeviceCount = 0;
        int signalColumnWork = 0;
        int signalColumnCalibration = 0;
        int signalColumnWidthPx = 0;
        QString signalColumnLabel;
        QStringList workHeaders;
        QStringList calibrationHeaders;
        std::function<void()> applyTableTypography;
    };

    struct ShellContext
    {
        QWidget* window = nullptr;
        QTabWidget* tabWidget = nullptr;
        QAction* actionResetDevices = nullptr;
        QToolBar* toolBar = nullptr;
        QStatusBar* statusBar = nullptr;
        QTableWidget* workModeTableWidget = nullptr;
        QTableWidget* calibrationTableWidget = nullptr;
        app::features::PollingStatusFeature* pollingStatusFeature = nullptr;
        app::presentation::controllers::StatusBarCoordinator* statusBarCoordinator = nullptr;
        int statusIoBlinkIntervalMs = 0;
        int statusIoActivityWindowMs = 0;
        int statusIndicatorLedSizePx = 0;
        int statusIndicatorWidthPx = 0;
        int statusIndicatorOffGray = 0;
        QString windowTitle;
        QSize fixedMainSize;
        std::function<void()> setupWorkModeTabLayout;
        std::function<void()> setupPrimarySettingsTabLayout;
        std::function<void()> setupCalibrationTabLayout;
        std::function<void()> setupAddressControlPanel;
    };

    void InitializeTables(const TablesContext& context) const;
    void InitializeShell(const ShellContext& context) const;
};
} // namespace app::features

#endif // APP_FEATURES_MAINWINDOWBOOTSTRAPFEATURE_H
