#ifndef APP_UI_PRESENTERS_SETTINGS_SETTINGSWRITEPRESENTER_H
#define APP_UI_PRESENTERS_SETTINGS_SETTINGSWRITEPRESENTER_H

#include "app/presentation/namespacealiases.h"
#include <functional>

#include <QString>

#include "domain/sgitem.h"

namespace app::presentation::presenters
{
class SettingsWritePresenter
{
public:
    struct Context
    {
        bool isRegistered = false;
        bool hasLifeCounterAccess = false;
        bool hasSerialNumberAccess = false;
        bool hasThresholdsAccess = false;
        bool hasTempThresholdsAccess = false;
        bool hasTempCompAccess = false;
        bool hasSensorTypeAccess = false;
        bool hasDeviceClassAccess = false;
        bool canResetCalibration = false;
        bool resetRequested = false;
        bool methaneSelected = true;
        bool tempCompTableOk = false;

        int lifeCounterValue = 0;
        uint8_t valveValue = 1;
        uint8_t sensorTypeValue = FLAG_CH4_TYPE;
        uint8_t deviceClassValue = FLAG_DOMESTIC;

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

        std::function<QString(int)> textAtRow;
    };

    struct Result
    {
        domain::PrimarySettings primarySettings{};
        domain::TempComp tempComp{};
        bool writeTempCompAfterPrimary = false;
    };

    static Result Build(const Context& context);
};
} // namespace app::presentation::presenters

#endif // APP_UI_PRESENTERS_SETTINGS_SETTINGSWRITEPRESENTER_H



