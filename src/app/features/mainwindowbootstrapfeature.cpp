#include "app/features/mainwindowbootstrapfeature.h"

#include <QHeaderView>
#include <QPainter>
#include <QGuiApplication>
#include <QScreen>
#include <QStatusBar>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QSizePolicy>
#include <QTabBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QToolBar>
#include <QWidget>
#include <QAction>
#include <QFontMetrics>

#include <algorithm>

#include "app/features/pollingsignalfeature.h"
#include "app/features/pollingstatusfeature.h"
#include "app/presentation/controllers/statusbarcoordinator.h"

namespace app::features
{
namespace
{
constexpr qreal kBaseLogicalDpi = 96.0;
constexpr int kTabBarWidthSafetyPaddingPx = 36;
constexpr qreal kCompactHeaderWidthFactor = 1.35;
constexpr qreal kRegularHeaderWidthFactor = 1.18;
constexpr qreal kTimeHeaderWidthFactor = 1.40;
constexpr qreal kTypeHeaderWidthFactor = 2.00;
constexpr qreal kSnHeaderWidthFactor = 3.00;

class NoSelectionPaintDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter,
               const QStyleOptionViewItem& option,
               const QModelIndex& index) const override
    {
        QStyleOptionViewItem opt(option);
        opt.state &= ~QStyle::State_Selected;
        opt.state &= ~QStyle::State_HasFocus;
        QStyledItemDelegate::paint(painter, opt, index);
    }
};

QScreen* resolveTargetScreen(QWidget* window)
{
    if (window != nullptr && window->screen() != nullptr)
        return window->screen();
    return QGuiApplication::primaryScreen();
}

QSize resolveFixedShellSize(const MainWindowBootstrapFeature::ShellContext& context)
{
    QSize size = context.fixedMainSize;

    const QScreen* screen = resolveTargetScreen(context.window);
    if (screen != nullptr)
    {
        const qreal logicalDpi = screen->logicalDotsPerInchX();
        if (logicalDpi > 0.0)
        {
            const qreal scale = std::max<qreal>(1.0, logicalDpi / kBaseLogicalDpi);
            size.setWidth(qRound(size.width() * scale));
            size.setHeight(qRound(size.height() * scale));
        }
    }

    if (context.tabWidget != nullptr)
    {
        context.tabWidget->ensurePolished();
        if (QTabBar* tabBar = context.tabWidget->findChild<QTabBar*>())
        {
            tabBar->ensurePolished();
            const int tabBarWidth = tabBar->sizeHint().width();
            if (tabBarWidth > 0)
                size.setWidth(std::max(size.width(), tabBarWidth + kTabBarWidthSafetyPaddingPx));
        }
    }

    if (screen != nullptr)
    {
        const QRect available = screen->availableGeometry();
        if (available.isValid() && !available.isEmpty())
        {
            size.setWidth(std::min(size.width(), available.width()));
            size.setHeight(std::min(size.height(), available.height()));
        }
    }

    return size;
}

int headerDrivenColumnWidth(QHeaderView* header,
                            const QString& title,
                            qreal factor,
                            int minimumWidth = 0,
                            const QString& contentSample = {},
                            int extraVisualWidth = 0)
{
    if (header == nullptr)
        return 0;

    const QFontMetrics metrics(header->font());
    const int textWidth = metrics.horizontalAdvance(title);
    const int sampleWidth = contentSample.isEmpty() ? 0 : metrics.horizontalAdvance(contentSample);
    const int margin = header->style()->pixelMetric(QStyle::PM_HeaderMargin, nullptr, header);
    return std::max(minimumWidth, qCeil(std::max(textWidth, sampleWidth) * factor) + margin * 2 + extraVisualWidth);
}

int headerAccessoryWidth(QHeaderView* header)
{
    if (header == nullptr)
        return 0;

    const int margin = header->style()->pixelMetric(QStyle::PM_HeaderMargin, nullptr, header);
    const int smallIcon = header->style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, header);
    return std::max(16, smallIcon) + margin;
}
} // namespace

void MainWindowBootstrapFeature::InitializeTables(const TablesContext& context) const
{
    if (context.workModeTableWidget == nullptr ||
        context.calibrationTableWidget == nullptr ||
        context.methaneTableWidget == nullptr ||
        context.carbonMonoxideTableWidget == nullptr)
        return;

    auto configurePollingTableBasics = [](QTableWidget* table) {
        if (table == nullptr)
            return;
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
        table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
        table->horizontalHeader()->setStretchLastSection(false);
        table->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        table->setMinimumHeight(0);
    };

    configurePollingTableBasics(context.workModeTableWidget);
    configurePollingTableBasics(context.calibrationTableWidget);
    context.methaneTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    context.methaneTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    context.carbonMonoxideTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    context.carbonMonoxideTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);

    if (!context.workHeaders.isEmpty() &&
        context.workModeTableWidget->columnCount() < context.workHeaders.size())
    {
        context.workModeTableWidget->setColumnCount(context.workHeaders.size());
        context.workModeTableWidget->setHorizontalHeaderLabels(context.workHeaders);
    }

    if (context.calibrationTableWidget->columnCount() < context.calibrationHeaders.size())
    {
        context.calibrationTableWidget->setColumnCount(context.calibrationHeaders.size());
        context.calibrationTableWidget->setHorizontalHeaderLabels(context.calibrationHeaders);
    }

    if (context.pollingSignalFeature != nullptr)
    {
        context.pollingSignalFeature->Setup({
            context.workModeTableWidget,
            context.calibrationTableWidget,
            context.signalColumnWork,
            context.signalColumnCalibration,
            context.signalColumnWidthPx
        });
        context.pollingSignalFeature->EnsureColumns(context.signalColumnLabel);
    }

    auto ensureDeviceTableShape = [](QTableWidget* table, int rowCount) {
        if (table == nullptr)
            return;

        const int columnCount = table->columnCount();
        table->setRowCount(rowCount);
        for (int row = 0; row < rowCount; ++row)
        {
            if (table->verticalHeaderItem(row) == nullptr)
                table->setVerticalHeaderItem(row, new QTableWidgetItem(QString::number(row + 1)));
            for (int col = 0; col < columnCount; ++col)
            {
                auto* item = table->item(row, col);
                if (item == nullptr)
                {
                    item = new QTableWidgetItem();
                    table->setItem(row, col, item);
                }
                item->setTextAlignment(Qt::AlignCenter);
            }
        }
    };

    ensureDeviceTableShape(context.workModeTableWidget, context.workDeviceCount);
    ensureDeviceTableShape(context.calibrationTableWidget, context.calibrationDeviceCount);

    const std::array<QTableWidget*, 4> tables = {
        context.workModeTableWidget,
        context.calibrationTableWidget,
        context.methaneTableWidget,
        context.carbonMonoxideTableWidget
    };
    for (auto* table : tables)
    {
        table->setAlternatingRowColors(true);
        table->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
    }

    if (context.applyTableTypography)
        context.applyTableTypography();

    auto alignColumnCenter = [](QTableWidget* table, int column) {
        for (int row = 0; row < table->rowCount(); ++row)
        {
            auto* item = table->item(row, column);
            if (item != nullptr)
                item->setTextAlignment(Qt::AlignCenter);
        }
    };
    const std::array<int, 9> workColumns = {0, 1, 2, 3, 4, 5, 6, 7, 8};
    for (int column : workColumns)
        alignColumnCenter(context.workModeTableWidget, column);
    const std::array<int, 6> calibrationColumns = {0, 1, 2, 3, 4, 5};
    for (int column : calibrationColumns)
        alignColumnCenter(context.calibrationTableWidget, column);

    const QString noSelectionVisual =
        "QTableWidget { selection-background-color: transparent; selection-color: palette(text); }"
        "QTableWidget::item:selected:active { background: transparent; color: palette(text); }"
        "QTableWidget::item:selected:!active { background: transparent; color: palette(text); }";
    context.workModeTableWidget->setStyleSheet(noSelectionVisual);
    context.calibrationTableWidget->setStyleSheet(noSelectionVisual);
    context.calibrationTableWidget->setItemDelegate(
        new NoSelectionPaintDelegate(context.calibrationTableWidget));
}

void MainWindowBootstrapFeature::InitializeShell(const ShellContext& context) const
{
    if (context.window == nullptr ||
        context.tabWidget == nullptr ||
        context.actionResetDevices == nullptr ||
        context.toolBar == nullptr ||
        context.statusBar == nullptr ||
        context.workModeTableWidget == nullptr ||
        context.calibrationTableWidget == nullptr)
        return;

    context.tabWidget->setVisible(false);
    context.actionResetDevices->setVisible(false);

    context.toolBar->toggleViewAction()->setEnabled(false);
    const int toolbarIconExtent =
        context.window->style()->pixelMetric(QStyle::PM_ToolBarIconSize, nullptr, context.toolBar);
    context.toolBar->setIconSize(QSize(toolbarIconExtent, toolbarIconExtent));
    context.statusBar->setSizeGripEnabled(false);

    context.window->setWindowTitle(context.windowTitle);

    if (context.pollingStatusFeature != nullptr)
    {
        context.pollingStatusFeature->Setup({
            context.statusBar,
            context.window,
            context.statusIoBlinkIntervalMs,
            context.statusIoActivityWindowMs,
            context.statusIndicatorLedSizePx,
            context.statusIndicatorWidthPx,
            context.statusIndicatorOffGray
        });
        if (context.statusBarCoordinator != nullptr)
            context.pollingStatusFeature->Bind({context.statusBarCoordinator});
        context.pollingStatusFeature->SetResponseNA();
    }

    if (context.workModeTableWidget->columnCount() > 0)
    {
        auto* workHeader = context.workModeTableWidget->horizontalHeader();
        const auto workTitle = [table = context.workModeTableWidget](int column) {
            return table->horizontalHeaderItem(column) != nullptr ? table->horizontalHeaderItem(column)->text() : QString();
        };

        workHeader->setSectionResizeMode(0, QHeaderView::Fixed);
        context.workModeTableWidget->setColumnWidth(
            0,
            headerDrivenColumnWidth(
                workHeader,
                workTitle(0),
                kTypeHeaderWidthFactor,
                0,
                QStringLiteral("CH4")));

        workHeader->setSectionResizeMode(1, QHeaderView::Fixed);
        context.workModeTableWidget->setColumnWidth(
            1,
            headerDrivenColumnWidth(
                workHeader,
                workTitle(1),
                kSnHeaderWidthFactor));

        if (context.workModeTableWidget->columnCount() > 2)
        {
            workHeader->setSectionResizeMode(2, QHeaderView::Fixed);
            context.workModeTableWidget->setColumnWidth(
                2,
                headerDrivenColumnWidth(workHeader, workTitle(2), kRegularHeaderWidthFactor));
        }

        if (context.workModeTableWidget->columnCount() > 3)
        {
            workHeader->setSectionResizeMode(3, QHeaderView::Fixed);
            context.workModeTableWidget->setColumnWidth(
                3,
                headerDrivenColumnWidth(workHeader, workTitle(3), kRegularHeaderWidthFactor));
        }

        if (context.workModeTableWidget->columnCount() > 4)
        {
            workHeader->setSectionResizeMode(4, QHeaderView::Fixed);
            context.workModeTableWidget->setColumnWidth(
                4,
                headerDrivenColumnWidth(workHeader, workTitle(4), kCompactHeaderWidthFactor));
        }

        if (context.workModeTableWidget->columnCount() > 5)
            workHeader->setSectionResizeMode(5, QHeaderView::Stretch);

        if (context.workModeTableWidget->columnCount() > 6)
        {
            workHeader->setSectionResizeMode(6, QHeaderView::Fixed);
            context.workModeTableWidget->setColumnWidth(
                6,
                headerDrivenColumnWidth(workHeader, workTitle(6), kCompactHeaderWidthFactor));
        }

        if (context.workModeTableWidget->columnCount() > 7)
        {
            workHeader->setSectionResizeMode(7, QHeaderView::Fixed);
            context.workModeTableWidget->setColumnWidth(
                7,
                headerDrivenColumnWidth(
                    workHeader,
                    workTitle(7),
                    kTimeHeaderWidthFactor,
                    0,
                    {},
                    headerAccessoryWidth(workHeader)));
        }

        if (context.workModeTableWidget->columnCount() > 8)
            workHeader->setSectionResizeMode(8, QHeaderView::Stretch);

        const int workSignalColumn = context.workModeTableWidget->columnCount() - 1;
        if (workSignalColumn >= 0)
        {
            workHeader->setSectionResizeMode(workSignalColumn, QHeaderView::Fixed);
            context.workModeTableWidget->setColumnWidth(
                workSignalColumn,
                headerDrivenColumnWidth(
                    workHeader,
                    workTitle(workSignalColumn),
                    kCompactHeaderWidthFactor,
                    69));
        }
    }
    if (context.calibrationTableWidget->columnCount() >= 6)
    {
        auto* calibrationHeader = context.calibrationTableWidget->horizontalHeader();
        const auto calibrationTitle = [table = context.calibrationTableWidget](int column) {
            return table->horizontalHeaderItem(column) != nullptr ? table->horizontalHeaderItem(column)->text() : QString();
        };

        calibrationHeader->setSectionResizeMode(0, QHeaderView::Fixed);
        context.calibrationTableWidget->setColumnWidth(
            0,
            headerDrivenColumnWidth(
                calibrationHeader,
                calibrationTitle(0),
                kTypeHeaderWidthFactor,
                0,
                QStringLiteral("CH4")));

        if (context.calibrationTableWidget->columnCount() > 1)
        {
            calibrationHeader->setSectionResizeMode(1, QHeaderView::Fixed);
            context.calibrationTableWidget->setColumnWidth(
                1,
                headerDrivenColumnWidth(
                    calibrationHeader,
                    calibrationTitle(1),
                    kSnHeaderWidthFactor));
        }

        if (context.calibrationTableWidget->columnCount() > 2)
        {
            calibrationHeader->setSectionResizeMode(2, QHeaderView::Fixed);
            context.calibrationTableWidget->setColumnWidth(
                2,
                headerDrivenColumnWidth(calibrationHeader, calibrationTitle(2), kRegularHeaderWidthFactor));
        }

        if (context.calibrationTableWidget->columnCount() > 3)
        {
            calibrationHeader->setSectionResizeMode(3, QHeaderView::Fixed);
            context.calibrationTableWidget->setColumnWidth(
                3,
                headerDrivenColumnWidth(calibrationHeader, calibrationTitle(3), kRegularHeaderWidthFactor));
        }

        if (context.calibrationTableWidget->columnCount() > 4)
        {
            calibrationHeader->setSectionResizeMode(4, QHeaderView::Fixed);
            context.calibrationTableWidget->setColumnWidth(
                4,
                headerDrivenColumnWidth(calibrationHeader, calibrationTitle(4), kCompactHeaderWidthFactor));
        }

        if (context.calibrationTableWidget->columnCount() > 5)
            calibrationHeader->setSectionResizeMode(5, QHeaderView::Stretch);

        const int calibrationSignalColumn = context.calibrationTableWidget->columnCount() - 1;
        if (calibrationSignalColumn >= 0)
        {
            calibrationHeader->setSectionResizeMode(calibrationSignalColumn, QHeaderView::Fixed);
            context.calibrationTableWidget->setColumnWidth(
                calibrationSignalColumn,
                headerDrivenColumnWidth(
                    calibrationHeader,
                    calibrationTitle(calibrationSignalColumn),
                    kCompactHeaderWidthFactor,
                    69));
        }
    }

    if (context.setupWorkModeTabLayout)
        context.setupWorkModeTabLayout();
    if (context.setupPrimarySettingsTabLayout)
        context.setupPrimarySettingsTabLayout();
    if (context.setupCalibrationTabLayout)
        context.setupCalibrationTabLayout();
    if (context.setupAddressControlPanel)
        context.setupAddressControlPanel();

    context.window->ensurePolished();
    const QSize fixedShellSize = resolveFixedShellSize(context);

    context.window->resize(fixedShellSize);
    context.window->setMinimumWidth(fixedShellSize.width());
    context.window->setMaximumWidth(fixedShellSize.width());
    context.window->setMinimumHeight(520);
    context.window->setMaximumHeight(QWIDGETSIZE_MAX);
}
} // namespace app::features
