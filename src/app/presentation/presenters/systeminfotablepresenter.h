#ifndef APP_UI_PRESENTERS_SYSTEMINFOTABLEPRESENTER_H
#define APP_UI_PRESENTERS_SYSTEMINFOTABLEPRESENTER_H

#include "app/presentation/namespacealiases.h"
#include <QString>
#include "protocol/model/sgitempayload.h"

class QTableWidget;

namespace device
{
struct DeviceCapabilities;
}

namespace app::presentation::presenters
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
} // namespace app::presentation::presenters

#endif // APP_UI_PRESENTERS_SYSTEMINFOTABLEPRESENTER_H



