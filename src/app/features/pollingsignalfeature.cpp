#include "app/features/pollingsignalfeature.h"

#include <QCursor>
#include <QHeaderView>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QToolTip>

#include "app/ui/theme.h"
#include "app/ui/widgets/linkqualitybarwidget.h"

namespace app::features
{
namespace
{
app::ui::widgets::LinkQualityBarWidget* ensureLinkQualityBarWidget(QTableWidget* table, int row, int column)
{
    if (table == nullptr || row < 0 || column < 0)
        return nullptr;

    if (auto* existing = dynamic_cast<app::ui::widgets::LinkQualityBarWidget*>(table->cellWidget(row, column)))
        return existing;

    auto* widget = new app::ui::widgets::LinkQualityBarWidget(table);
    table->setCellWidget(row, column, widget);
    return widget;
}

void removeLinkQualityBarWidget(QTableWidget* table, int row, int column)
{
    if (table == nullptr || row < 0 || column < 0)
        return;
    if (QWidget* widget = table->cellWidget(row, column))
    {
        table->removeCellWidget(row, column);
        widget->deleteLater();
    }
}

QColor resolveRowBackgroundColor(QTableWidget* table, int row, int signalColumn)
{
    if (table == nullptr || row < 0 || row >= table->rowCount())
        return {};

    for (int column = 0; column < table->columnCount(); ++column)
    {
        if (column == signalColumn || table->cellWidget(row, column) != nullptr)
            continue;
        auto* item = table->item(row, column);
        if (item == nullptr)
            continue;
        const QBrush brush = item->background();
        if (brush.style() == Qt::NoBrush)
            continue;
        const QColor color = brush.color();
        if (color.isValid())
            return color;
    }
    return {};
}

QColor resolveSignalCellBackgroundColor(QTableWidget* table,
                                        int row,
                                        int signalColumn,
                                        bool rowExcluded)
{
    const QColor rowColor = resolveRowBackgroundColor(table, row, signalColumn);
    if (rowColor.isValid())
        return rowColor;
    return rowExcluded ? ::ui::theme::kDisabled : ::ui::theme::kNormal;
}
} // namespace

void PollingSignalFeature::Setup(const SetupContext& context)
{
    workTable_ = context.workTable;
    calibrationTable_ = context.calibrationTable;
    workSignalColumn_ = context.workSignalColumn;
    calibrationSignalColumn_ = context.calibrationSignalColumn;
    signalColumnWidthPx_ = context.signalColumnWidthPx;
}

void PollingSignalFeature::EnsureColumns(const QString& title)
{
    const auto ensureTableSignalColumn = [&title](QTableWidget* table, int signalColumn) {
        if (table == nullptr || signalColumn < 0)
            return;
        if (table->columnCount() <= signalColumn)
            table->setColumnCount(signalColumn + 1);
        auto* label = table->horizontalHeaderItem(signalColumn);
        if (label == nullptr)
            table->setHorizontalHeaderItem(signalColumn, new QTableWidgetItem(title));
        else
            label->setText(title);
    };

    ensureTableSignalColumn(workTable_, workSignalColumn_);
    ensureTableSignalColumn(calibrationTable_, calibrationSignalColumn_);

    if (workTable_ != nullptr && workSignalColumn_ >= 0)
    {
        workTable_->horizontalHeader()->setSectionResizeMode(workSignalColumn_, QHeaderView::Fixed);
        workTable_->setColumnWidth(workSignalColumn_, signalColumnWidthPx_);
    }
    if (calibrationTable_ != nullptr && calibrationSignalColumn_ >= 0)
    {
        calibrationTable_->horizontalHeader()->setSectionResizeMode(calibrationSignalColumn_, QHeaderView::Fixed);
        calibrationTable_->setColumnWidth(calibrationSignalColumn_, signalColumnWidthPx_);
    }
}

void PollingSignalFeature::RecordRequestIssued(int absoluteAddr)
{
    pollSignalStats_.recordRequestIssued(absoluteAddr);
}

void PollingSignalFeature::RecordSuccess(int absoluteAddr)
{
    pollSignalStats_.recordSuccess(absoluteAddr);
}

void PollingSignalFeature::RecordError(int absoluteAddr)
{
    pollSignalStats_.recordError(absoluteAddr);
}

void PollingSignalFeature::UpdateCellsForRow(int row, int absoluteAddr, int activeCount, const QVector<int>& excluded)
{
    UpdateSignalCell(workTable_, row, absoluteAddr, activeCount, excluded);
    UpdateSignalCell(calibrationTable_, row, absoluteAddr, activeCount, excluded);
}

void PollingSignalFeature::RefreshTooltipsForCurrentRange(int baseAddr,
                                                          int activeCount,
                                                          const QVector<int>& excluded)
{
    const auto refreshForTable = [this, baseAddr, activeCount, &excluded](QTableWidget* table) {
        if (table == nullptr)
            return;

        const int signalColumn = SignalColumnForTable(table);
        if (signalColumn < 0 || signalColumn >= table->columnCount())
            return;

        for (int row = 0; row < table->rowCount(); ++row)
        {
            auto* item = table->item(row, signalColumn);
            if (item == nullptr)
                continue;

            if (row < activeCount && !excluded.contains(row))
            {
                const int absoluteAddr = baseAddr + row;
                const QString tooltip = pollSignalStats_.signalTooltipForAddr(absoluteAddr);
                item->setToolTip(tooltip);
                if (auto* bar = dynamic_cast<app::ui::widgets::LinkQualityBarWidget*>(table->cellWidget(row, signalColumn)))
                    bar->setToolTip(tooltip);
            }
            else
            {
                item->setToolTip(QString());
            }
        }
    };

    refreshForTable(workTable_);
    refreshForTable(calibrationTable_);
}

void PollingSignalFeature::RefreshVisibleTooltipAtCursor(int baseAddr,
                                                         int activeCount,
                                                         const QVector<int>& excluded)
{
    if (!QToolTip::isVisible())
        return;

    const QPoint globalPos = QCursor::pos();
    const auto refreshForTable = [this, globalPos, baseAddr, activeCount, &excluded](QTableWidget* table) -> bool {
        if (table == nullptr || table->viewport() == nullptr || !table->isVisible())
            return false;

        const int signalColumn = SignalColumnForTable(table);
        if (signalColumn < 0 || signalColumn >= table->columnCount())
            return false;

        const QPoint viewportPos = table->viewport()->mapFromGlobal(globalPos);
        if (!table->viewport()->rect().contains(viewportPos))
            return false;

        auto* item = table->itemAt(viewportPos);
        if (item == nullptr || item->column() != signalColumn)
            return false;

        const int row = item->row();
        if (row < 0 || row >= activeCount || excluded.contains(row))
            return false;

        const int absoluteAddr = baseAddr + row;
        const QString tooltip = pollSignalStats_.signalTooltipForAddr(absoluteAddr);
        if (tooltip.isEmpty())
            return false;

        const QRect cellRect = table->visualItemRect(item);
        QToolTip::showText(globalPos, tooltip, table->viewport(), cellRect, 5000);
        return true;
    };

    if (refreshForTable(workTable_))
        return;
    refreshForTable(calibrationTable_);
}

void PollingSignalFeature::RefreshCellsForCurrentRange(int baseAddr,
                                                       int activeCount,
                                                       const QVector<int>& excluded,
                                                       bool preserveExcluded)
{
    const auto refreshForTable = [this, baseAddr, activeCount, &excluded, preserveExcluded](QTableWidget* table) {
        if (table == nullptr)
            return;

        const int signalColumn = SignalColumnForTable(table);
        if (signalColumn < 0 || signalColumn >= table->columnCount())
            return;

        for (int row = 0; row < table->rowCount(); ++row)
        {
            auto* item = table->item(row, signalColumn);
            if (item == nullptr)
            {
                item = new QTableWidgetItem();
                item->setTextAlignment(Qt::AlignCenter);
                table->setItem(row, signalColumn, item);
            }

            if (row < activeCount && !excluded.contains(row))
            {
                ensureLinkQualityBarWidget(table, row, signalColumn);
                UpdateSignalCell(table, row, baseAddr + row, activeCount, excluded);
            }
            else
            {
                if (preserveExcluded && row < activeCount && excluded.contains(row))
                    continue;
                removeLinkQualityBarWidget(table, row, signalColumn);
                item->setText(QString());
                item->setToolTip(QString());
                item->setBackground(
                    row < activeCount && excluded.contains(row)
                        ? QBrush(::ui::theme::kDisabled)
                        : QBrush(::ui::theme::kNormal));
            }
        }
    };

    refreshForTable(workTable_);
    refreshForTable(calibrationTable_);
}

void PollingSignalFeature::ResetStats()
{
    pollSignalStats_.reset();
}

void PollingSignalFeature::ResetScheduling()
{
    pollingProbeScheduler_.ResetAll();
}

void PollingSignalFeature::ApplyEnabled(bool enabled,
                                        int baseAddr,
                                        int activeCount,
                                        const QVector<int>& excluded)
{
    pollSignalStats_.setEnabled(enabled);

    const auto applyForTable = [this, enabled](QTableWidget* table) {
        if (table == nullptr)
            return;
        const int signalColumn = SignalColumnForTable(table);
        if (signalColumn < 0 || signalColumn >= table->columnCount())
            return;
        table->setColumnHidden(signalColumn, !enabled);
    };

    applyForTable(workTable_);
    applyForTable(calibrationTable_);
    RefreshCellsForCurrentRange(baseAddr, activeCount, excluded);
}

bool PollingSignalFeature::ShouldDeferInRange(int absoluteAddr,
                                              int baseAddr,
                                              int activeDeviceCount,
                                              const QVector<int>& excluded)
{
    return pollingProbeScheduler_.ShouldDeferInRange(absoluteAddr, baseAddr, activeDeviceCount, excluded);
}

void PollingSignalFeature::ConsumeDeferred(int absoluteAddr)
{
    pollingProbeScheduler_.ConsumeDeferred(absoluteAddr);
}

void PollingSignalFeature::MarkNoReply(int absoluteAddr)
{
    pollingProbeScheduler_.MarkNoReply(absoluteAddr);
}

void PollingSignalFeature::MarkSuccess(int absoluteAddr)
{
    pollingProbeScheduler_.MarkSuccess(absoluteAddr);
}

void PollingSignalFeature::OnScheduled(int absoluteAddr)
{
    pollingProbeScheduler_.OnScheduled(absoluteAddr);
}

void PollingSignalFeature::ResetForNonPolledAddrs(int baseAddr,
                                                  int activeDeviceCount,
                                                  const QVector<int>& excluded)
{
    pollingProbeScheduler_.ResetForNonPolledAddrs(baseAddr, activeDeviceCount, excluded);
}

bool PollingSignalFeature::ShouldKeepLastDataOnNoReply(int absoluteAddr) const
{
    if (!pollSignalStats_.hasSuccessfulHistoryForAddr(absoluteAddr))
        return false;

    const int level = pollSignalStats_.signalLevelForAddr(absoluteAddr);
    return level > 0;
}

int PollingSignalFeature::TransientNoReplyTintSignalLevel(int absoluteAddr) const
{
    if (pollSignalStats_.errorBurstForAddr(absoluteAddr) <= 0)
        return -1;

    const int level = pollSignalStats_.signalLevelForAddr(absoluteAddr);
    if (level < 0 || level >= 4)
        return -1;
    return level;
}

bool PollingSignalFeature::ConsumeTooltipRefreshDue(qint64 nowMs, qint64 intervalMs)
{
    if ((nowMs - tooltipLastRefreshMs_) < intervalMs)
        return false;
    tooltipLastRefreshMs_ = nowMs;
    return true;
}

int PollingSignalFeature::SignalColumnForTable(const QTableWidget* table) const
{
    if (table == workTable_)
        return workSignalColumn_;
    if (table == calibrationTable_)
        return calibrationSignalColumn_;
    return -1;
}

void PollingSignalFeature::UpdateSignalCell(QTableWidget* table,
                                            int row,
                                            int absoluteAddr,
                                            int activeCount,
                                            const QVector<int>& excluded)
{
    if (table == nullptr || row < 0 || row >= table->rowCount())
        return;

    const int signalColumn = SignalColumnForTable(table);
    if (signalColumn < 0 || signalColumn >= table->columnCount())
        return;

    if (row >= activeCount || excluded.contains(row))
    {
        removeLinkQualityBarWidget(table, row, signalColumn);
        auto* item = table->item(row, signalColumn);
        if (item == nullptr)
        {
            item = new QTableWidgetItem();
            item->setTextAlignment(Qt::AlignCenter);
            table->setItem(row, signalColumn, item);
        }
        item->setText(QString());
        item->setToolTip(QString());
        item->setBackground(
            excluded.contains(row)
                ? QBrush(::ui::theme::kDisabled)
                : QBrush(::ui::theme::kNormal));
        return;
    }

    auto* item = table->item(row, signalColumn);
    if (item == nullptr)
    {
        item = new QTableWidgetItem();
        item->setTextAlignment(Qt::AlignCenter);
        table->setItem(row, signalColumn, item);
    }

    const int samples = pollSignalStats_.signalSamplesForAddr(absoluteAddr);
    const int level = pollSignalStats_.signalLevelForAddr(absoluteAddr);
    if (auto* bar = ensureLinkQualityBarWidget(table, row, signalColumn))
    {
        bar->setState(level, samples, true);
        bar->setRowBackgroundColor(resolveSignalCellBackgroundColor(table, row, signalColumn, false));
        bar->setToolTip(pollSignalStats_.signalTooltipForAddr(absoluteAddr));
    }
    item->setText(QString());
    item->setToolTip(pollSignalStats_.signalTooltipForAddr(absoluteAddr));
}
} // namespace app::features
