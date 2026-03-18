#ifndef APP_UI_CONTROLLERS_HEADERDRAGSELECTIONCONTROLLER_H
#define APP_UI_CONTROLLERS_HEADERDRAGSELECTIONCONTROLLER_H

#include "app/presentation/namespacealiases.h"
#include <functional>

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
        std::function<void(int, int, QHeaderView*, bool)> onRangeSelected;
    };

    bool HandleEvent(QObject* watched, QEvent* event, const Context& context);
    bool ConsumeSuppressNextClick();

private:
    bool headerDragSelectionActive = false;
    bool suppressNextHeaderClick = false;
    int headerDragStartRow = -1;
    int headerDragEndRow = -1;
    QHeaderView* activeHeaderForDrag = nullptr;
    bool dragExcludeRange = true;
};
} // namespace app::presentation::controllers

#endif // APP_UI_CONTROLLERS_HEADERDRAGSELECTIONCONTROLLER_H



