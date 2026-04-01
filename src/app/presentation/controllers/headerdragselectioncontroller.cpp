#include "app/presentation/controllers/headerdragselectioncontroller.h"

#include <algorithm>

#include <QEvent>
#include <QHeaderView>
#include <QMouseEvent>
#include <QObject>
#include <QWidget>

namespace app::presentation::controllers
{
namespace
{
int rowAtOrNearest(QHeaderView* header, const QPoint& pos, int maxRows)
{
    if (header == nullptr || header->viewport() == nullptr || maxRows <= 0)
        return -1;

    const int width = std::max(1, header->viewport()->width());
    const int height = std::max(1, header->viewport()->height());
    const QPoint probe(width / 2, std::clamp(pos.y(), 0, height - 1));
    const int row = header->logicalIndexAt(probe);
    return (row >= 0 && row < maxRows) ? row : -1;
}
} // namespace

void HeaderDragSelectionController::ApplyLiveRange(const Context& context, QHeaderView* header, int currentRow)
{
    if (context.rowStateAt == nullptr || context.onRowStateSet == nullptr)
        return;

    const int previousStart = std::min(headerDragStartRow, headerDragEndRow);
    const int previousEnd = std::max(headerDragStartRow, headerDragEndRow);
    const int currentStart = std::min(headerDragStartRow, currentRow);
    const int currentEnd = std::max(headerDragStartRow, currentRow);
    const int unionStart = std::min(previousStart, currentStart);
    const int unionEnd = std::max(previousEnd, currentEnd);

    for (int row = unionStart; row <= unionEnd; ++row)
    {
        if (!originalRowStates_.contains(row))
            originalRowStates_.emplace(row, context.rowStateAt(row, header));

        const bool inCurrentRange = (row >= currentStart && row <= currentEnd);
        const bool desiredState = inCurrentRange ? dragExcludeRange : originalRowStates_.at(row);
        context.onRowStateSet(row, header, desiredState);
    }

    headerDragEndRow = currentRow;
    headerDragAppliedRange = (currentStart != currentEnd);

    if (context.onRowsChanged)
        context.onRowsChanged(header);
}

bool HeaderDragSelectionController::HandleEvent(QObject* watched, QEvent* event, const Context& context)
{
    QHeaderView* header = nullptr;
    if (context.workHeader != nullptr && watched == context.workHeader->viewport())
        header = context.workHeader;
    else if (context.calibrationHeader != nullptr && watched == context.calibrationHeader->viewport())
        header = context.calibrationHeader;

    if (header == nullptr)
        return false;

    bool handled = false;

    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick)
    {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (mouseEvent->button() == Qt::LeftButton || mouseEvent->button() == Qt::RightButton)
        {
            const int row = header->logicalIndexAt(mouseEvent->position().toPoint());
            const int maxRows = context.maxRowsForHeader ? context.maxRowsForHeader(header) : 0;
            if (row >= 0 && row < maxRows)
            {
                headerDragSelectionActive = true;
                headerDragStartRow = row;
                headerDragEndRow = row;
                headerDragAppliedRange = false;
                activeHeaderForDrag = header;
                dragExcludeRange = (mouseEvent->button() == Qt::LeftButton);
                originalRowStates_.clear();
                if (context.rowStateAt != nullptr)
                    originalRowStates_.emplace(row, context.rowStateAt(row, header));
                if (header->viewport() != nullptr)
                    header->viewport()->grabMouse();

                handled = true;
            }
        }
    }
    else if (event->type() == QEvent::MouseMove)
    {
        if (headerDragSelectionActive && activeHeaderForDrag == header)
        {
            auto* mouseEvent = static_cast<QMouseEvent*>(event);
            const Qt::MouseButtons pressedButtons = mouseEvent->buttons();
            const bool dragButtonPressed = dragExcludeRange
                ? (pressedButtons & Qt::LeftButton)
                : (pressedButtons & Qt::RightButton);
            if (dragButtonPressed)
            {
                const int maxRows = context.maxRowsForHeader ? context.maxRowsForHeader(header) : 0;
                const int row = rowAtOrNearest(header, mouseEvent->position().toPoint(), maxRows);
                if (row >= 0 && row < maxRows &&
                    (row != headerDragStartRow || headerDragAppliedRange))
                {
                    ApplyLiveRange(context, header, row);
                    handled = true;
                }
            }
        }
    }
    else if (event->type() == QEvent::MouseButtonRelease)
    {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        const bool matchingDragButton = dragExcludeRange
            ? (mouseEvent->button() == Qt::LeftButton)
            : (mouseEvent->button() == Qt::RightButton);
        if (headerDragSelectionActive && activeHeaderForDrag == header && matchingDragButton)
        {
            const int maxRows = context.maxRowsForHeader ? context.maxRowsForHeader(header) : 0;
            const int releaseRow = rowAtOrNearest(header, mouseEvent->position().toPoint(), maxRows);
            if (releaseRow >= 0 && releaseRow < maxRows && releaseRow != headerDragEndRow)
                ApplyLiveRange(context, header, releaseRow);

            const int start = std::min(headerDragStartRow, headerDragEndRow);
            const int end = std::max(headerDragStartRow, headerDragEndRow);
            headerDragSelectionActive = false;
            activeHeaderForDrag = nullptr;
            if (header->viewport() != nullptr && header->viewport()->mouseGrabber() == header->viewport())
                header->viewport()->releaseMouse();

            if (start >= 0 && end >= 0 && !headerDragAppliedRange && start == end)
            {
                if (dragExcludeRange && context.onSingleRowToggled)
                {
                    context.onSingleRowToggled(start, header);
                }
            }

            headerDragAppliedRange = false;
            originalRowStates_.clear();
            handled = true;
        }
    }

    return handled;
}
} // namespace app::presentation::controllers
