#include "app/ui/trend/trendwindow.h"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWhatsThis>

#include "app/core/utf8text.h"
#include "app/ui/trend/trendinfoformatter.h"
#include "app/ui/trend/trendplotwidget.h"

namespace app::ui::trend
{
namespace
{
QString helpButtonToolTip()
{
    return app::core::utf8::u8s(u8"Короткая справка");
}

QString exportCsvDialogTitle()
{
    return app::core::utf8::u8s(u8"Экспорт в CSV");
}
} // namespace

TrendWindow::TrendWindow(int deviceAddr, std::unique_ptr<TrendWindowAdapter> adapter, QWidget* parent)
    : QDialog(parent)
    , deviceAddr(deviceAddr)
    , adapter_(std::move(adapter))
{
    setWindowFlags((windowFlags() & ~Qt::WindowContextHelpButtonHint) | Qt::WindowMinMaxButtonsHint);
    setWindowTitle(BuildWindowTitle());
    resize(900, 460);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(10, 10, 10, 10);

    auto* hint = new QLabel(app::core::utf8::u8s(u8"Данные хранятся только в памяти до закрытия этого окна."), this);
    hint->setStyleSheet("color: #5a5a5a;");
    rootLayout->addWidget(hint);

    legendLabel = new QLabel(this);
    legendLabel->setTextFormat(Qt::RichText);
    legendLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    legendLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    legendLabel->setStyleSheet("color: #4b5563;");

    auto* statsLayout = new QHBoxLayout();
    statsLabel = new QLabel(this);
    statsLabel->setTextFormat(Qt::RichText);
    statsLabel->setStyleSheet("color: #404040;");
    statsLabel->setWordWrap(true);
    statsLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    statsLabel->setText(TrendInfoFormatter::BuildEmptyStatsHtml(adapter_->DisplaySpec(), false));
    statsLayout->addWidget(statsLabel, 1);

    auto* metricsHelpButton = new QToolButton(this);
    metricsHelpButton->setText("?");
    metricsHelpButton->setAutoRaise(true);
    metricsHelpButton->setToolTip(helpButtonToolTip());
    metricsHelpButton->setFixedWidth(24);
    metricsHelpButton->setPopupMode(QToolButton::InstantPopup);
    auto* helpMenu = new QMenu(metricsHelpButton);
    QAction* metricsHelpAction = helpMenu->addAction(app::core::utf8::u8s(u8"Метрики окна"));
    QAction* rulerHelpAction = helpMenu->addAction(app::core::utf8::u8s(u8"A/B-линейка"));
    QAction* navigationHelpAction = helpMenu->addAction(app::core::utf8::u8s(u8"Навигация по графику"));
    metricsHelpButton->setMenu(helpMenu);
    auto showHelpPopup = [metricsHelpButton](const QString& html) {
        QTimer::singleShot(0, metricsHelpButton, [metricsHelpButton, html]() {
            QWhatsThis::showText(
                metricsHelpButton->mapToGlobal(QPoint(metricsHelpButton->width(), metricsHelpButton->height())),
                html,
                metricsHelpButton);
        });
    };
    connect(metricsHelpAction, &QAction::triggered, this, [this, showHelpPopup]() {
        showHelpPopup(TrendInfoFormatter::BuildMetricsQuickHelpHtml(adapter_->DisplaySpec()));
    });
    connect(rulerHelpAction, &QAction::triggered, this, [this, showHelpPopup]() {
        showHelpPopup(TrendInfoFormatter::BuildRulerQuickHelpHtml(adapter_->DisplaySpec()));
    });
    connect(navigationHelpAction, &QAction::triggered, this, [showHelpPopup]() {
        showHelpPopup(TrendInfoFormatter::BuildNavigationQuickHelpHtml());
    });
    statsLayout->addWidget(metricsHelpButton, 0, Qt::AlignTop);

    rootLayout->addLayout(statsLayout);
    plotWidget = TrendPlotWidget::Create(this);
    plotWidget->SetStatsCallback([this](const QString& text) {
        if (statsLabel != nullptr)
            statsLabel->setText(text);
    });
    plotWidget->SetRulerCallback([this](const QString& text) {
        if (rulerLabel != nullptr)
            rulerLabel->setText(text);
    });
    plotWidget->SetExportCsvCallback([this]() { ExportToCsv(); });
    plotWidget->SetSecondaryChannelVisibilityChangedCallback(
        [this](bool showSecondaryChannel) { UpdateLegend(showSecondaryChannel); });
    rootLayout->addWidget(plotWidget, 1);

    rulerLabel = new QLabel(this);
    rulerLabel->setTextFormat(Qt::RichText);
    rulerLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    rulerLabel->setWordWrap(true);
    rulerLabel->setStyleSheet("color: #374151;");
    rulerLabel->setText(TrendInfoFormatter::BuildRulerHintHtml());

    auto* footerLayout = new QHBoxLayout();
    footerLayout->setContentsMargins(0, 0, 0, 0);
    footerLayout->setSpacing(12);
    footerLayout->addWidget(rulerLabel, 1);
    footerLayout->addWidget(legendLabel, 0, Qt::AlignRight | Qt::AlignVCenter);
    rootLayout->addLayout(footerLayout);

    UpdateLegend(false);
}

TrendWindow::~TrendWindow() = default;

void TrendWindow::SetDeviceSerial(uint serial)
{
    if (deviceSerial == serial)
        return;
    deviceSerial = serial;
    setWindowTitle(BuildWindowTitle());
}

void TrendWindow::AppendSample(const TrendInputSample& sample)
{
    samples.push_back({sample.time, sample.primaryValue, sample.secondaryValue});
    adapter_->AppendEvents(eventPoints, sample);

    constexpr int maxSamples = 10000;
    constexpr int maxEvents = 3000;
    if (samples.size() > maxSamples)
        samples.remove(0, samples.size() - maxSamples);
    if (eventPoints.size() > maxEvents)
        eventPoints.remove(0, eventPoints.size() - maxEvents);

    if (samples.size() <= 1)
    {
        FlushPlotRefresh();
        return;
    }

    SchedulePlotRefresh();
}

void TrendWindow::SchedulePlotRefresh()
{
    if (refreshScheduled || plotWidget == nullptr)
        return;

    refreshScheduled = true;
    QTimer::singleShot(kPlotRefreshIntervalMs, this, [this]() {
        refreshScheduled = false;
        FlushPlotRefresh();
    });
}

void TrendWindow::FlushPlotRefresh()
{
    if (plotWidget == nullptr)
        return;
    plotWidget->SetData(samples, eventPoints, adapter_->DisplaySpec());
}

QString TrendWindow::ExportCsvDefaultFileName() const
{
    return adapter_->ExportDefaultFileName(deviceAddr, deviceSerial);
}

QString TrendWindow::BuildWindowTitle() const
{
    return adapter_->BuildWindowTitle(deviceAddr, deviceSerial);
}

void TrendWindow::UpdateLegend(bool showSecondaryChannel)
{
    if (legendLabel == nullptr)
        return;
    legendLabel->setText(TrendInfoFormatter::BuildLegendHtml(adapter_->DisplaySpec(), showSecondaryChannel));
}

void TrendWindow::ExportToCsv()
{
    const QString selectedPath = QFileDialog::getSaveFileName(
        this,
        exportCsvDialogTitle(),
        ExportCsvDefaultFileName(),
        QStringLiteral("CSV (*.csv)"));
    if (selectedPath.isEmpty())
        return;

    adapter_->ExportSamples(samples, selectedPath);
}

} // namespace app::ui::trend
