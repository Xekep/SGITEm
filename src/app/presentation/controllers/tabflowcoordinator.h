#ifndef APP_UI_CONTROLLERS_TABFLOWCOORDINATOR_H
#define APP_UI_CONTROLLERS_TABFLOWCOORDINATOR_H

#include "app/presentation/namespacealiases.h"
#include <functional>

#include <QTableWidget>
#include <QVector>

namespace app::presentation::controllers
{
class TabFlowCoordinator
{
public:
    struct Context
    {
        int newTabIndex = 0;
        int& lastTabIndex;
        int workTabIndex = 1;
        int calibrationTabIndex = 2;
        int dedicatedSessionIndex = 0;
        int pollTimerTickMs = 0;
        int& pollIndex;

        std::function<void(int)> disconnectSessionByIndex;
        std::function<QTableWidget*(int)> tableForTab;
        std::function<void(QTableWidget*, bool)> resetTableHeader;
        std::function<void()> resetPollingController;
        std::function<void()> setSendRequestMode;
        std::function<void(int)> startPollTimer;
        std::function<void()> onPollingRestartFromNonPolling;
        std::function<void(int, QTableWidget*)> onPollingTabEntered;
        std::function<void(int)> onNonPollingTabEntered;
    };

    void HandleTabChanged(Context& context) const;
};
} // namespace app::presentation::controllers

#endif // APP_UI_CONTROLLERS_TABFLOWCOORDINATOR_H



