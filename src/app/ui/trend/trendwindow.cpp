#include "app/ui/trend/trendwindow.h"

#include <QCoreApplication>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QToolButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWhatsThis>

#include "app/ui/services/trendcsvexporter.h"
#include "app/ui/trend/trendinfoformatter.h"
#include "app/ui/trend/trendplotwidget.h"
#include "protocol/model/sgitempayload.h"

namespace app::ui::trend
{

namespace {

QString trTrend(const char* sourceText)
{
    return QCoreApplication::translate("TrendWindow", sourceText);
}

} // namespace

TrendWindow::TrendWindow(int deviceAddr, int sensorType, QWidget* parent)
    : QDialog(parent)
    , deviceAddr(deviceAddr)
    , sensorType(sensorType)
{
    setWindowFlags((windowFlags() & ~Qt::WindowContextHelpButtonHint) | Qt::WindowMinMaxButtonsHint);
    setWindowTitle(BuildWindowTitle());
    resize(900, 460);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(10, 10, 10, 10);

    auto* hint = new QLabel(trTrend("Данные хранятся только в памяти до закрытия этого окна."), this);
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
    statsLabel->setText(
        TrendInfoFormatter::BuildEmptyStatsHtml(SensorUnits(), false));
    statsLayout->addWidget(statsLabel, 1);

    auto* metricsHelpButton = new QToolButton(this);
    metricsHelpButton->setText("?");
    metricsHelpButton->setAutoRaise(true);
    metricsHelpButton->setToolTip(trTrend("Короткая справка"));
    metricsHelpButton->setFixedWidth(24);
    metricsHelpButton->setPopupMode(QToolButton::InstantPopup);
    auto* helpMenu = new QMenu(metricsHelpButton);
    QAction* metricsHelpAction = helpMenu->addAction(trTrend("Метрики окна"));
    QAction* rulerHelpAction = helpMenu->addAction(trTrend("A/B-линейка"));
    QAction* navigationHelpAction = helpMenu->addAction(trTrend("Навигация по графику"));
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
        showHelpPopup(TrendInfoFormatter::BuildMetricsQuickHelpHtml(SensorUnits()));
    });
    connect(rulerHelpAction, &QAction::triggered, this, [this, showHelpPopup]() {
        showHelpPopup(TrendInfoFormatter::BuildRulerQuickHelpHtml(SensorUnits()));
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
    plotWidget->SetVoltageVisibilityChangedCallback([this](bool showVoltage) { UpdateLegend(showVoltage); });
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

void TrendWindow::SetDeviceSerial(uint serial)
{
    if (deviceSerial == serial)
        return;
    deviceSerial = serial;
    setWindowTitle(BuildWindowTitle());
}

void TrendWindow::AppendSample(double concentration, double voltage, int newSensorType, uint16_t iFlags)
{
    sensorType = newSensorType;
    const auto now = QDateTime::currentDateTime();
    samples.push_back({now, concentration, voltage});

    const auto events = eventDetector_.Detect(iFlags, now, concentration);
    for (const auto& eventPoint : events)
        eventPoints.push_back(eventPoint);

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
    if(refreshScheduled || plotWidget == nullptr)
        return;

    refreshScheduled = true;
    QTimer::singleShot(kPlotRefreshIntervalMs, this, [this]() {
        refreshScheduled = false;
        FlushPlotRefresh();
    });
}

void TrendWindow::FlushPlotRefresh()
{
    if(plotWidget == nullptr)
        return;
    plotWidget->SetData(samples, eventPoints, SensorUnits());
}

QString TrendWindow::SensorUnits() const
{
    if (sensorType == FLAG_CO_TYPE)
        return "ppm";
    return "vol.%";
}

QString TrendWindow::ExportCsvDefaultFileName() const
{
    return app::ui::services::TrendCsvExporter::DefaultFileName(deviceAddr, sensorType, deviceSerial);
}

QString TrendWindow::BuildWindowTitle() const
{
    if (deviceSerial > 0)
        return trTrend("Тренд датчика #%1 (SN %2)").arg(deviceAddr).arg(deviceSerial);
    return trTrend("Тренд датчика #%1").arg(deviceAddr);
}

void TrendWindow::UpdateLegend(bool showVoltage)
{
    if (legendLabel == nullptr)
        return;
    legendLabel->setText(TrendInfoFormatter::BuildLegendHtml(showVoltage));
}

void TrendWindow::ExportToCsv()
{
    QString defaultPath = ExportCsvDefaultFileName();
    const QString selectedPath = QFileDialog::getSaveFileName(
        this,
        trTrend("Экспорт в CSV"),
        defaultPath,
        "CSV (*.csv)");
    if (selectedPath.isEmpty())
        return;

    app::ui::services::TrendCsvExporter::Export(samples, selectedPath);
}

} // namespace app::ui::trend















