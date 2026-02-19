#ifndef APP_UI_PRESENTERS_PRIMARYSETTINGSWRITEPRESENTER_H
#define APP_UI_PRESENTERS_PRIMARYSETTINGSWRITEPRESENTER_H

#include <functional>
#include <QString>

#include "domain/sgitem.h"

namespace app::ui::presenters
{
class PrimarySettingsWritePresenter
{
public:
    struct Context
    {
        bool isRegistered = false;
        std::function<bool(const QString&)> hasKeyInfo;
        std::function<QString(int)> textAtRow;

        int rowAddress = -1;
        int rowSerial = -1;
        int rowThreshold1 = -1;
        int rowThreshold2 = -1;
        int rowOverload = -1;
        int rowTempThreshold1 = -1;
        int rowTempThreshold2 = -1;
        int rowTCompTemp1 = -1;
        int rowTCompTemp2 = -1;
        int rowTCompTemp3 = -1;
        int rowTCompCoeff1 = -1;
        int rowTCompCoeff2 = -1;
        int rowTCompCoeff3 = -1;
        int rowTCompCoeff4 = -1;

        int valveIndex = -1;
        int classIndex = -1;
        int sensorIndex = -1;
        int lifeCounterValue = 0;
        bool resetRequested = false;
        bool tempCompTableOk = false;
    };

    struct Result
    {
        domain::PrimarySettings primarySettings{};
        domain::TempComp tempComp{};
        bool writeTempCompAfterPrimary = false;
    };

    static Result Build(const Context& context);
};
} // namespace app::ui::presenters

#endif // APP_UI_PRESENTERS_PRIMARYSETTINGSWRITEPRESENTER_H
