#include "app/presentation/controllers/headerdragselectioncontroller.h"

#include <algorithm>

#include <QEvent>
#include <QHeaderView>
#include <QMouseEvent>
#include <QObject>

namespace app::presentation::controllers
{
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
                headerSingleTogglePreviewApplied = false;
                activeHeaderForDrag = header;
                dragExcludeRange = (mouseEvent->button() == Qt::LeftButton);
                originalRowStates_.clear();
                if (context.rowStateAt != nullptr)
                    originalRowStates_.emplace(row, context.rowStateAt(row, header));

                if (dragExcludeRange &&
                    context.rowStateAt != nullptr &&
                    context.onRowStateSet != nullptr)
                {
                    context.onRowStateSet(row, header, !originalRowStates_.at(row));
                    headerSingleTogglePreviewApplied = true;
                    if (context.onRowsChanged)
                        context.onRowsChanged(header);
                }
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
                const int row = header->logicalIndexAt(mouseEvent->position().toPoint());
                const int maxRows = context.maxRowsForHeader ? context.maxRowsForHeader(header) : 0;
                if (row >= 0 && row < maxRows)
                    ApplyLiveRange(context, header, row);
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
            const int releaseRow = header->logicalIndexAt(mouseEvent->position().toPoint());
            const int maxRows = context.maxRowsForHeader ? context.maxRowsForHeader(header) : 0;
            if (releaseRow >= 0 && releaseRow < maxRows && releaseRow != headerDragEndRow)
                ApplyLiveRange(context, header, releaseRow);

            const int start = std::min(headerDragStartRow, headerDragEndRow);
            const int end = std::max(headerDragStartRow, headerDragEndRow);
            headerDragSelectionActive = false;
            activeHeaderForDrag = nullptr;

            if (start >= 0 && end >= 0 && !headerDragAppliedRange && start == end)
            {
                if (!headerSingleTogglePreviewApplied &&
                    dragExcludeRange &&
                    context.onSingleRowToggled)
                {
                    context.onSingleRowToggled(start, header);
                }
            }

            headerDragAppliedRange = false;
            headerSingleTogglePreviewApplied = false;
            originalRowStates_.clear();
        }
    }

    return header != nullptr;
}
} // namespace app::presentation::controllers
