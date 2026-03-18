#ifndef APP_UI_PRESENTERS_DEVICETABLEPRESENTER_H
#define APP_UI_PRESENTERS_DEVICETABLEPRESENTER_H

#include "app/presentation/namespacealiases.h"
#include "protocol/model/sgitempayload.h"

class QTableWidget;

namespace app::presentation::presenters
{
class DeviceTablePresenter
{
public:
    static void ApplyPollingSuccess(QTableWidget* table,
                                    int row,
                                    int absoluteAddr,
                                    const domain::SgitemData& data,
                                    bool deprecatedProtocol,
                                    bool markTempCompInvalid,
                                    bool isWorkMode);

    static void ApplyPollingNoReply(QTableWidget* table, int row, int absoluteAddr);
};
} // namespace app::presentation::presenters

#endif // APP_UI_PRESENTERS_DEVICETABLEPRESENTER_H



