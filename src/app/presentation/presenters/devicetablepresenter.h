#ifndef APP_UI_PRESENTERS_DEVICETABLEPRESENTER_H
#define APP_UI_PRESENTERS_DEVICETABLEPRESENTER_H

class QTableWidget;

namespace domain
{
struct SgitemData;
}

namespace app::ui::presenters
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
} // namespace app::ui::presenters

#endif // APP_UI_PRESENTERS_DEVICETABLEPRESENTER_H
