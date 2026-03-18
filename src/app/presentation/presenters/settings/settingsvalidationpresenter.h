#ifndef APP_UI_PRESENTERS_SETTINGS_SETTINGSVALIDATIONPRESENTER_H
#define APP_UI_PRESENTERS_SETTINGS_SETTINGSVALIDATIONPRESENTER_H

#include "app/presentation/namespacealiases.h"
#include <functional>

#include <QColor>
#include <QString>

namespace app::presentation::presenters
{
class SettingsValidationPresenter
{
public:
    struct Context
    {
        bool isRegistered = false;
        bool hasSerialNumberAccess = false;
        bool hasThresholdsAccess = false;
        bool hasTempThresholdsAccess = false;
        bool hasTempCompAccess = false;
        bool hasDeviceClassAccess = false;
        bool hasSensorTypeAccess = false;

        bool methaneSelected = true;
        bool valveValid = true;
        bool classValid = true;
        bool sensorValid = true;

        int rowAddress = -1;
        int rowSerial = -1;
        int rowThreshold1 = -1;
        int rowThreshold2 = -1;
        int rowOverload = -1;
        int rowValveMode = -1;
        int rowTempThreshold1 = -1;
        int rowTempThreshold2 = -1;
        int rowTCompTemp1 = -1;
        int rowTCompTemp2 = -1;
        int rowTCompTemp3 = -1;
        int rowTCompCoeff1 = -1;
        int rowTCompCoeff2 = -1;
        int rowTCompCoeff3 = -1;
        int rowTCompCoeff4 = -1;

        QColor normalColor;
        QColor errorColor;

        std::function<QString(int)> textAtRow;
        std::function<void(int, const QColor&)> setRowColor;
    };

    struct Result
    {
        bool settingsTableOk = false;
        bool tempCompTableOk = true;
    };

    static Result Evaluate(const Context& context);
};
} // namespace app::presentation::presenters

#endif // APP_UI_PRESENTERS_SETTINGS_SETTINGSVALIDATIONPRESENTER_H



