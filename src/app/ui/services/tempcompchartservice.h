#ifndef APP_UI_SERVICES_TEMPCOMPCHARTSERVICE_H
#define APP_UI_SERVICES_TEMPCOMPCHARTSERVICE_H

#include "device/devicesession.h"
#include "protocol/model/sgitempayload.h"

#include <unordered_map>

class QDialog;
class QLabel;
class QVBoxLayout;
class QWidget;

namespace app::core
{
class Chart;
}

namespace app::ui::services
{
class TempCompChartService
{
public:
    struct Context
    {
        QWidget* parent = nullptr;
        int absoluteAddr = -1;
        bool portOpen = false;
        bool connected = false;
        const protocol::model::SgitemData* data = nullptr;
        device::DeviceCapabilities capabilities;
        bool createIfMissing = true;
    };

    void ShowFromContext(const Context& context);

private:
    struct WindowState
    {
        QDialog* dialog = nullptr;
        QLabel* title = nullptr;
        QLabel* legend = nullptr;
        QLabel* modelCoeff = nullptr;
        QLabel* tempCoeff = nullptr;
        QWidget* chartHost = nullptr;
        app::core::Chart* chart = nullptr;
    };

    WindowState* ensureWindow(const Context& context, bool isCh4);
    void rebuildChart(WindowState& windowState,
                      const protocol::model::SgitemData& data,
                      bool isCh4,
                      const device::DeviceCapabilities& caps) const;

    std::unordered_map<int, WindowState> windows_;
};
} // namespace app::ui::services

#endif // APP_UI_SERVICES_TEMPCOMPCHARTSERVICE_H

