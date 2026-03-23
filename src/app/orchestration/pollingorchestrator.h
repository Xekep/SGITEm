#ifndef APP_ORCHESTRATION_POLLINGORCHESTRATOR_H
#define APP_ORCHESTRATION_POLLINGORCHESTRATOR_H

#include "app/features/pollingsignalfeature.h"
#include "app/features/pollingstatusfeature.h"
#include "app/features/pollingtabsfeature.h"
#include "app/features/pollingvisualsfeature.h"
#include "app/presentation/controllers/headerdragselectioncontroller.h"
#include "app/presentation/controllers/tabflowcoordinator.h"
#include "app/presentation/controllers/polling/pollcadencecontroller.h"
#include "app/presentation/controllers/polling/pollenginecontroller.h"
#include "app/presentation/presenters/polling/pollheaderpresenter.h"
#include "app/presentation/presenters/polling/pollpresenter.h"
#include "app/presentation/presenters/polling/pollrowstylepresenter.h"
#include "app/presentation/presenters/polling/pollviewpresenter.h"

namespace app::orchestration
{
class PollingOrchestrator
{
public:
    void Initialize(int activeDeviceCount)
    {
        pollingVisualsFeature_.Initialize(activeDeviceCount);
        pollingSignalFeature_.ResetScheduling();
        pollCadenceController_.Reset();
    }

    app::presentation::polling::PollCadenceController& Cadence() { return pollCadenceController_; }
    app::presentation::polling::PollEngineController& Engine() { return pollEngineController_; }
    app::features::PollingSignalFeature& Signals() { return pollingSignalFeature_; }
    app::features::PollingStatusFeature& Status() { return pollingStatusFeature_; }
    app::features::PollingTabsFeature& Tabs() { return pollingTabsFeature_; }
    app::features::PollingVisualsFeature& Visuals() { return pollingVisualsFeature_; }
    app::presentation::controllers::HeaderDragSelectionController& HeaderDragSelection() { return headerDragSelectionController_; }
    app::presentation::controllers::TabFlowCoordinator& TabFlow() { return tabFlowCoordinator_; }
    app::presentation::polling::PollPresenter& Presenter() { return pollPresenter_; }
    app::presentation::polling::PollViewPresenter& ViewPresenter() { return pollViewPresenter_; }
    app::presentation::polling::PollRowStylePresenter& RowStylePresenter() { return pollRowStylePresenter_; }
    app::presentation::polling::PollHeaderPresenter& HeaderPresenter() { return pollHeaderPresenter_; }

private:
    app::presentation::polling::PollCadenceController pollCadenceController_;
    app::presentation::polling::PollEngineController pollEngineController_;
    app::features::PollingSignalFeature pollingSignalFeature_;
    app::features::PollingStatusFeature pollingStatusFeature_;
    app::features::PollingTabsFeature pollingTabsFeature_;
    app::features::PollingVisualsFeature pollingVisualsFeature_;
    app::presentation::controllers::HeaderDragSelectionController headerDragSelectionController_;
    app::presentation::controllers::TabFlowCoordinator tabFlowCoordinator_;
    app::presentation::polling::PollPresenter pollPresenter_;
    app::presentation::polling::PollViewPresenter pollViewPresenter_;
    app::presentation::polling::PollRowStylePresenter pollRowStylePresenter_;
    app::presentation::polling::PollHeaderPresenter pollHeaderPresenter_;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_POLLINGORCHESTRATOR_H
