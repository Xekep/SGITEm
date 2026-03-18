#ifndef APP_UI_PRESENTERS_SETTINGS_SETTINGSREADPRESENTER_H
#define APP_UI_PRESENTERS_SETTINGS_SETTINGSREADPRESENTER_H

#include "app/presentation/namespacealiases.h"
#include <optional>
#include <QString>
#include <QVector>
#include "protocol/model/sgitempayload.h"

namespace device
{
struct DeviceCapabilities;
}

namespace app::presentation::presenters
{
class SettingsReadPresenter
{
public:
    struct RowValue
    {
        int row = -1;
        QString value;
    };

    struct Context
    {
        int rowVersion = -1;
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

        int defaultTempThreshold1 = 40;
        int defaultTempThreshold2 = 70;
        int defaultTCompTemp1 = 13;
        int defaultTCompTemp2 = 27;
        int defaultTCompTemp3 = 40;
        double defaultTCompCoeff1 = 1.0;
        double defaultTCompCoeff2 = 0.915;
        double defaultTCompCoeff3 = 0.9;
        double defaultTCompCoeff4 = 1.075;

        bool hasValveCombo = false;
        bool hasClassCombo = false;
        bool hasSensorCombo = false;
        bool disableTempComp = false;
    };

    struct Result
    {
        QString versionText;
        QVector<RowValue> values;
        std::optional<int> lifeCounter;
        int valveIndex = -1;
        int classIndex = -1;
        int sensorIndex = -1;
    };

    static Result BuildNoData(const Context& context);
    static Result BuildFromDevice(const Context& context,
                                  const domain::SgitemData& data,
                                  const device::DeviceCapabilities& caps);
};
} // namespace app::presentation::presenters

#endif // APP_UI_PRESENTERS_SETTINGS_SETTINGSREADPRESENTER_H



