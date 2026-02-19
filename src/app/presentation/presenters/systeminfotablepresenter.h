#ifndef APP_UI_PRESENTERS_SYSTEMINFOTABLEPRESENTER_H
#define APP_UI_PRESENTERS_SYSTEMINFOTABLEPRESENTER_H

#include <QString>

class QTableWidget;

namespace domain
{
struct SgitemData;
}

namespace device
{
struct DeviceCapabilities;
}

namespace app::ui::presenters
{
class SystemInfoTablePresenter
{
public:
    static void Clear(QTableWidget* table);
    static void Populate(QTableWidget* table,
                         const domain::SgitemData& data,
                         const device::DeviceCapabilities& caps,
                         const QString& protocolName);
};
} // namespace app::ui::presenters

#endif // APP_UI_PRESENTERS_SYSTEMINFOTABLEPRESENTER_H
