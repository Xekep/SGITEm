#include "app/ui/windows/workmodetab.h"

#include "ui_mainwindow.h"

#include <QFontDatabase>
#include <QGroupBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QStyle>
#include <QTabWidget>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <utility>
#include "app/core/utf8text.h"

namespace app::ui::tabs
{
WorkModeTab::WorkModeTab(Ui::MainWindow* ui)
    : ui_(ui)
{
}

void WorkModeTab::SetupLayout(std::function<void()> onStopwatchChanged)
{
    if (ui_ == nullptr || ui_->workModeTab == nullptr || ui_->workModeTab->layout() != nullptr)
        return;

    onStopwatchChanged_ = std::move(onStopwatchChanged);
    auto* tabLayout = new QVBoxLayout(ui_->workModeTab);
    tabLayout->setContentsMargins(6, 6, 6, 6);
    tabLayout->setSpacing(4);

    auto* workGroup = new QGroupBox(QString(), ui_->workModeTab);
    auto* workGroupLayout = new QVBoxLayout(workGroup);
    workGroupLayout->setContentsMargins(6, 6, 6, 6);
    workGroupLayout->setSpacing(4);

    auto* topRow = new QWidget(workGroup);
    auto* topLayout = new QHBoxLayout(topRow);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(6);

    if (ui_->workRangeHintLabel != nullptr)
    {
        ui_->workRangeHintLabel->setVisible(false);
    }

    if (ui_->workToolbarContainer != nullptr)
        ui_->workToolbarContainer->setVisible(false);
    workGroupLayout->addWidget(topRow, 0);
    workGroupLayout->addWidget(ui_->workModeTableWidget, 1);
    tabLayout->addWidget(workGroup, 1);
    SetupStopwatch();
}

std::optional<int> WorkModeTab::ResolveContextMenuRow(const QPoint& pos, int maxDeviceCount) const
{
    auto* table = Table();
    if (table == nullptr)
        return std::nullopt;

    int row = table->rowAt(pos.y());
    if (row < 0)
    {
        auto* item = table->itemAt(pos);
        if (item == nullptr)
            return std::nullopt;
        row = item->row();
    }

    if (row < 0 || row >= maxDeviceCount)
        return std::nullopt;

    return row;
}

QTableWidget* WorkModeTab::Table() const
{
    return ui_ == nullptr ? nullptr : ui_->workModeTableWidget;
}

void WorkModeTab::SetupStopwatch()
{
    if (stopwatchIndicator_ != nullptr)
        return;

    auto* header = TableHeader();
    if (header == nullptr || header->viewport() == nullptr)
        return;

    stopwatchIndicator_ = new QToolButton(header->viewport());
    stopwatchIndicator_->setObjectName(QStringLiteral("workModeStopwatchHeaderIndicator"));
    stopwatchIndicator_->setIcon(QIcon(QStringLiteral(":/icons/stopwatch.png")));
    stopwatchIndicator_->setIconSize(QSize(16, 16));
    stopwatchIndicator_->setCheckable(true);
    stopwatchIndicator_->setAutoRaise(true);
    stopwatchIndicator_->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    stopwatchIndicator_->setStyleSheet(
        QStringLiteral(
            "QToolButton#workModeStopwatchHeaderIndicator {"
            " border: none;"
            " border-radius: 3px;"
            " padding: 0px;"
            " background: transparent;"
            "}"
            "QToolButton#workModeStopwatchHeaderIndicator:hover,"
            "QToolButton#workModeStopwatchHeaderIndicator[headerHover=\"true\"] {"
            " background: rgba(0, 0, 0, 20);"
            "}"
            "QToolButton#workModeStopwatchHeaderIndicator:pressed,"
            "QToolButton#workModeStopwatchHeaderIndicator:checked {"
            " background: rgba(0, 0, 0, 34);"
            "}"));
    header->viewport()->setMouseTracking(true);
    header->viewport()->installEventFilter(this);
    connect(header, &QHeaderView::sectionResized, this, [this](int, int, int) {
        UpdateStopwatchGeometry();
    });
    connect(header, &QHeaderView::sectionMoved, this, [this](int, int, int) {
        UpdateStopwatchGeometry();
    });
    connect(header, &QHeaderView::geometriesChanged, this, [this]() {
        UpdateStopwatchGeometry();
    });
    connect(ui_->tabWidget, &QTabWidget::currentChanged, this, &WorkModeTab::UpdateStopwatchGeometry);
    SyncStopwatchIndicator();
}

void WorkModeTab::ToggleStopwatch()
{
    if (stopwatch_.IsActive())
    {
        ClearStopwatch();
        return;
    }

    stopwatch_.Start();
    SyncStopwatchIndicator();
    if (onStopwatchChanged_)
        onStopwatchChanged_();
}

void WorkModeTab::ClearStopwatch()
{
    stopwatch_.Clear();
    SyncStopwatchIndicator();
    if (onStopwatchChanged_)
        onStopwatchChanged_();
}

void WorkModeTab::SyncStopwatchIndicator()
{
    if (stopwatchIndicator_ == nullptr)
        return;

    const bool active = stopwatch_.IsActive();
    stopwatchIndicator_->setChecked(active);
    stopwatchIndicator_->setToolTip(
        active
            ? app::core::utf8::u8s(u8"Остановить и очистить время срабатывания")
            : app::core::utf8::u8s(u8"Запустить отсчёт времени до второго порога"));
    stopwatchIndicator_->setStatusTip(stopwatchIndicator_->toolTip());
    UpdateStopwatchGeometry();
}

QHeaderView* WorkModeTab::TableHeader() const
{
    return (ui_ == nullptr || ui_->workModeTableWidget == nullptr) ? nullptr
                                                                    : ui_->workModeTableWidget->horizontalHeader();
}

bool WorkModeTab::ShouldShowStopwatchIndicator() const
{
    auto* header = TableHeader();
    return ui_ != nullptr &&
           ui_->tabWidget != nullptr &&
           ui_->tabWidget->currentWidget() == ui_->workModeTab &&
           header != nullptr &&
           kTriggerTimeColumn < ui_->workModeTableWidget->columnCount() &&
           !header->isSectionHidden(kTriggerTimeColumn);
}

bool WorkModeTab::IsStopwatchSection(const QPoint& pos) const
{
    auto* header = TableHeader();
    return ShouldShowStopwatchIndicator() &&
           header != nullptr &&
           header->logicalIndexAt(pos) == kTriggerTimeColumn;
}

void WorkModeTab::SetStopwatchHover(bool hovered)
{
    if (stopwatchIndicator_ == nullptr)
        return;

    if (stopwatchIndicator_->property("headerHover").toBool() == hovered)
        return;

    stopwatchIndicator_->setProperty("headerHover", hovered);
    stopwatchIndicator_->style()->unpolish(stopwatchIndicator_);
    stopwatchIndicator_->style()->polish(stopwatchIndicator_);
    stopwatchIndicator_->update();
}

QRect WorkModeTab::StopwatchIndicatorRect() const
{
    auto* header = TableHeader();
    if (header == nullptr)
        return {};

    const int sectionX = header->sectionViewportPosition(kTriggerTimeColumn);
    const int sectionWidth = header->sectionSize(kTriggerTimeColumn);
    const QSize indicatorSize(20, 20);
    const int x = sectionX + std::max(2, sectionWidth - indicatorSize.width() - 4);
    const int y = std::max(0, (header->height() - indicatorSize.height()) / 2);
    return QRect(QPoint(x, y), indicatorSize);
}

void WorkModeTab::UpdateStopwatchGeometry()
{
    if (stopwatchIndicator_ == nullptr)
        return;

    const bool visible = ShouldShowStopwatchIndicator();
    stopwatchIndicator_->setVisible(visible);
    if (!visible)
    {
        SetStopwatchHover(false);
        stopwatchPressArmed_ = false;
        stopwatchIndicator_->setDown(false);
        if (auto* header = TableHeader(); header != nullptr && header->viewport() != nullptr)
            header->viewport()->unsetCursor();
        return;
    }

    const QRect rect = StopwatchIndicatorRect();
    stopwatchIndicator_->setFixedSize(rect.size());
    stopwatchIndicator_->move(rect.topLeft());
    stopwatchIndicator_->raise();
}

bool WorkModeTab::eventFilter(QObject* watched, QEvent* event)
{
    auto* header = TableHeader();
    if (header == nullptr || header->viewport() == nullptr || watched != header->viewport())
        return false;

    switch (event->type())
    {
    case QEvent::MouseMove:
    {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        const bool overSection = IsStopwatchSection(mouseEvent->position().toPoint());
        SetStopwatchHover(overSection);
        header->viewport()->setCursor(overSection ? Qt::PointingHandCursor : Qt::ArrowCursor);
        if (stopwatchPressArmed_ && stopwatchIndicator_ != nullptr)
            stopwatchIndicator_->setDown(overSection);
        return false;
    }
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
    {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (mouseEvent->button() != Qt::LeftButton || !IsStopwatchSection(mouseEvent->position().toPoint()))
            return false;

        stopwatchPressArmed_ = true;
        SetStopwatchHover(true);
        if (stopwatchIndicator_ != nullptr)
            stopwatchIndicator_->setDown(true);
        return true;
    }
    case QEvent::MouseButtonRelease:
    {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (mouseEvent->button() != Qt::LeftButton || !stopwatchPressArmed_)
            return false;

        stopwatchPressArmed_ = false;
        const bool overSection = IsStopwatchSection(mouseEvent->position().toPoint());
        if (stopwatchIndicator_ != nullptr)
            stopwatchIndicator_->setDown(false);
        SetStopwatchHover(overSection);
        header->viewport()->setCursor(overSection ? Qt::PointingHandCursor : Qt::ArrowCursor);
        if (overSection)
            ToggleStopwatch();
        return true;
    }
    case QEvent::Leave:
        stopwatchPressArmed_ = false;
        if (stopwatchIndicator_ != nullptr)
            stopwatchIndicator_->setDown(false);
        SetStopwatchHover(false);
        header->viewport()->unsetCursor();
        return false;
    default:
        return false;
    }
}

QVector<int> WorkModeTab::RefreshStopwatch(const QVector<StopwatchRow>& rows, bool force)
{
    auto* table = Table();
    if (table == nullptr || table->columnCount() <= kTriggerTimeColumn)
        return {};

    QVector<int> triggeredRows;
    const int rowCount = std::min(table->rowCount(), static_cast<int>(rows.size()));
    if (stopwatch_.IsActive())
    {
        for (int row = 0; row < rowCount; ++row)
        {
            const auto& input = rows[row];
            if (!input.excluded &&
                stopwatch_.RegisterTriggeredIfNeeded(input.absoluteAddress, input.tripStartedMonotonicMs))
                triggeredRows.push_back(row);
        }
    }

    if (stopwatch_.ShouldSkipRefresh(force, !triggeredRows.isEmpty()))
        return triggeredRows;

    QFont fixedFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    fixedFont.setPointSize(table->font().pointSize());
    for (int row = 0; row < table->rowCount(); ++row)
    {
        auto* item = table->item(row, kTriggerTimeColumn);
        if (item == nullptr)
        {
            item = new QTableWidgetItem();
            item->setTextAlignment(Qt::AlignCenter);
            table->setItem(row, kTriggerTimeColumn, item);
        }

        const auto input = row < rowCount ? rows[row] : StopwatchRow{};
        const auto display = stopwatch_.PresentRow(input.absoluteAddress, input.showTime, input.excluded);
        item->setText(display.text);
        fixedFont.setWeight(display.triggered ? QFont::ExtraBold : QFont::Normal);
        item->setFont(fixedFont);
        item->setForeground(display.accented ? QBrush(QColor(168, 92, 0)) : QBrush());
    }

    stopwatch_.MarkRendered();
    return triggeredRows;
}

} // namespace app::ui::tabs

