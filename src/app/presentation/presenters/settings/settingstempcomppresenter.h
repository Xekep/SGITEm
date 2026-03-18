#ifndef APP_UI_PRESENTERS_SETTINGS_SETTINGSTEMPCOMPPRESENTER_H
#define APP_UI_PRESENTERS_SETTINGS_SETTINGSTEMPCOMPPRESENTER_H

#include "app/presentation/namespacealiases.h"
#include <functional>
#include <QString>
#include <QVector>

namespace app::presentation::presenters
{
class SettingsTempCompPresenter
{
public:
    struct Context
    {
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
        bool tempOrderOk = false;
        bool coeffOk = false;
        bool tempCompTableOk = false;
        QVector<int> invalidTempRows;
        QVector<int> invalidCoeffRows;
    };

    static Result Evaluate(const Context& context);
};
} // namespace app::presentation::presenters

#endif // APP_UI_PRESENTERS_SETTINGS_SETTINGSTEMPCOMPPRESENTER_H



