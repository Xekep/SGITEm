#ifndef APP_UI_PRESENTERS_POLLING_POLLVIEWPRESENTER_H
#define APP_UI_PRESENTERS_POLLING_POLLVIEWPRESENTER_H

#include "app/presentation/namespacealiases.h"
#include <functional>

#include <QTableWidget>

#include "protocol/model/sgitempayload.h"
#include "device/devicesession.h"

namespace app::presentation::presenters
{
class PollViewPresenter
{
public:
    struct SuccessContext
    {
        bool isWorkTab = false;
        bool isCalibrationTab = false;
        bool hasTempCompAccess = false;
        bool tempCompTableOk = true;
        bool deprecatedProtocol = false;
        int baseAddr = 0;
        int index = 0;
        QTableWidget* activeTable = nullptr;
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
        const domain::SgitemData& data;
        const device::DeviceCapabilities& capabilities;
        std::function<void(int, bool)> setNoReplyFlag;
        std::function<void(int, const domain::SgitemData&, const device::DeviceCapabilities&)> onExternalData;
        std::function<void()> onResponseOk;
    };

    struct NoReplyContext
    {
        int baseAddr = 0;
        int index = 0;
        QTableWidget* activeTable = nullptr;
        QTableWidget* workTable = nullptr;
        QTableWidget* calibrationTable = nullptr;
        std::function<void(int, bool)> setNoReplyFlag;
        std::function<void(int)> onClearExternalData;
        std::function<void()> onResponseNoReply;
    };

    struct AfterResponseContext
    {
        bool isCalibrationTab = false;
        std::function<void()> onCalibrationRefresh;
        std::function<void()> onClearQueryStatus;
    };

    void ApplySuccess(const SuccessContext& context) const;
    void ApplyNoReply(const NoReplyContext& context) const;
    void ApplyAfterResponse(const AfterResponseContext& context) const;
};
} // namespace app::presentation::presenters

#endif // APP_UI_PRESENTERS_POLLING_POLLVIEWPRESENTER_H




