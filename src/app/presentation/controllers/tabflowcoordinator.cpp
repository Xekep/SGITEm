#include "app/presentation/controllers/tabflowcoordinator.h"

namespace app::ui::controllers
{
void TabFlowCoordinator::HandleTabChanged(Context& context) const
{
    const bool previousWasPollingTab =
        (context.lastTabIndex == context.workTabIndex || context.lastTabIndex == context.calibrationTabIndex);
    const bool currentIsPollingTab =
        (context.newTabIndex == context.workTabIndex || context.newTabIndex == context.calibrationTabIndex);
    const bool switchingBetweenPollingTabs =
        previousWasPollingTab && currentIsPollingTab && context.lastTabIndex != context.newTabIndex;

    if (!currentIsPollingTab)
    {
        if (context.setSendRequestMode)
            context.setSendRequestMode();
        if (context.onNonPollingTabEntered)
            context.onNonPollingTabEntered(context.newTabIndex);
        context.lastTabIndex = context.newTabIndex;
        return;
    }

    if (context.disconnectSessionByIndex)
        context.disconnectSessionByIndex(context.dedicatedSessionIndex);

    QTableWidget* table = context.tableForTab ? context.tableForTab(context.newTabIndex) : nullptr;
    if (table == nullptr)
    {
        context.lastTabIndex = context.newTabIndex;
        return;
    }

    if (context.resetTableHeader)
        context.resetTableHeader(table, false);
    if (!switchingBetweenPollingTabs)
    {
        if (context.setSendRequestMode)
            context.setSendRequestMode();
        if (context.resetPollingController)
            context.resetPollingController();
    }
    if (context.startPollTimer)
        context.startPollTimer(context.pollTimerTickMs);

    if (!switchingBetweenPollingTabs)
    {
        context.noReplyRows.fill(false);
        if (context.clearPollingTable)
            context.clearPollingTable(table);
        context.pollIndex = 0;
    }

    if (context.onPollingTabEntered)
        context.onPollingTabEntered(context.newTabIndex, table);
    context.lastTabIndex = context.newTabIndex;
}
} // namespace app::ui::controllers
