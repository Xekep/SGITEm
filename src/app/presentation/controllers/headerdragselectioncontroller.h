#ifndef APP_UI_CONTROLLERS_HEADERDRAGSELECTIONCONTROLLER_H
#define APP_UI_CONTROLLERS_HEADERDRAGSELECTIONCONTROLLER_H

#include <functional>
#include <unordered_map>

class QObject;
class QEvent;
class QHeaderView;

namespace app::presentation::controllers
{
class HeaderDragSelectionController
{
public:
    struct Context
    {
        QHeaderView* workHeader = nullptr;
        QHeaderView* calibrationHeader = nullptr;
        std::function<int(QHeaderView*)> maxRowsForHeader;
        std::function<bool(int, QHeaderView*)> rowStateAt;
        std::function<void(int, QHeaderView*, bool)> onRowStateSet;
        std::function<void(int, QHeaderView*)> onSingleRowToggled;
        std::function<void(QHeaderView*)> onRowsChanged;
    };

    bool HandleEvent(QObject* watched, QEvent* event, const Context& context);

private:
    void ApplyLiveRange(const Context& context, QHeaderView* header, int currentRow);

private:
    bool headerDragSelectionActive = false;
    int headerDragStartRow = -1;
    int headerDragEndRow = -1;
    bool headerDragAppliedRange = false;
    bool headerSingleTogglePreviewApplied = false;
    QHeaderView* activeHeaderForDrag = nullptr;
    bool dragExcludeRange = true;
    std::unordered_map<int, bool> originalRowStates_;
};
} // namespace app::presentation::controllers

#endif // APP_UI_CONTROLLERS_HEADERDRAGSELECTIONCONTROLLER_H
