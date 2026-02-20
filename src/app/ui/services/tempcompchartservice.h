#ifndef APP_UI_SERVICES_TEMPCOMPCHARTSERVICE_H
#define APP_UI_SERVICES_TEMPCOMPCHARTSERVICE_H

#include "device/devicesession.h"
#include "domain/sgitemdata.h"

class QWidget;

namespace app::ui::services
{
class TempCompChartService
{
public:
    struct Context
    {
        QWidget* parent = nullptr;
        bool portOpen = false;
        bool connected = false;
        const domain::SgitemData* data = nullptr;
        device::DeviceCapabilities capabilities;
    };

    void ShowFromContext(const Context& context) const;
};
} // namespace app::ui::services

#endif // APP_UI_SERVICES_TEMPCOMPCHARTSERVICE_H
