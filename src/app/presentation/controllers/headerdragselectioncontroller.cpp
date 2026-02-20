#include "app/presentation/controllers/headerdragselectioncontroller.h"

#include <algorithm>

#include <QEvent>
#include <QHeaderView>
#include <QMouseEvent>
#include <QObject>

namespace app::ui::controllers
{
bool HeaderDragSelectionController::HandleEvent(QObject* watched, QEvent* event, const Context& context)
{
    QHeaderView* header = nullptr;
    if (context.workHeader != nullptr && watched == context.workHeader->viewport())
        header = context.workHeader;
    else if (context.calibrationHeader != nullptr && watched == context.calibrationHeader->viewport())
        header = context.calibrationHeader;

    if (header == nullptr)
        return false;

    if (event->type() == QEvent::MouseButtonPress)
    {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (mouseEvent->button() == Qt::LeftButton)
        {
            const int row = header->logicalIndexAt(mouseEvent->position().toPoint());
            const int maxRows = context.maxRowsForHeader ? context.maxRowsForHeader(header) : 0;
            if (row >= 0 && row < maxRows)
            {
                suppressNextHeaderClick = false;
                headerDragSelectionActive = true;
                headerDragStartRow = row;
                headerDragEndRow = row;
                activeHeaderForDrag = header;
            }
        }
    }
    else if (event->type() == QEvent::MouseMove)
    {
        if (headerDragSelectionActive && activeHeaderForDrag == header)
        {
            auto* mouseEvent = static_cast<QMouseEvent*>(event);
            if (mouseEvent->buttons() & Qt::LeftButton)
            {
                const int row = header->logicalIndexAt(mouseEvent->position().toPoint());
                const int maxRows = context.maxRowsForHeader ? context.maxRowsForHeader(header) : 0;
                if (row >= 0 && row < maxRows)
                    headerDragEndRow = row;
            }
        }
    }
    else if (event->type() == QEvent::MouseButtonRelease)
    {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (headerDragSelectionActive && activeHeaderForDrag == header && mouseEvent->button() == Qt::LeftButton)
        {
            const int start = std::min(headerDragStartRow, headerDragEndRow);
            const int end = std::max(headerDragStartRow, headerDragEndRow);
            headerDragSelectionActive = false;
            activeHeaderForDrag = nullptr;

            if (start >= 0 && end >= 0 && end - start >= 1)
            {
                suppressNextHeaderClick = true;
                if (context.onRangeSelected)
                    context.onRangeSelected(start, end, header);
            }
        }
    }

    return header != nullptr;
}

bool HeaderDragSelectionController::ConsumeSuppressNextClick()
{
    if (!suppressNextHeaderClick)
        return false;

    suppressNextHeaderClick = false;
    return true;
}
} // namespace app::ui::controllers
