#include "app/ui/trend/sgitemtrendwindowadapter.h"

#include <QCoreApplication>

#include "app/ui/services/trendcsvexporter.h"
#include "protocol/model/sgitempayload.h"

namespace app::ui::trend
{
namespace
{
QString trTrend(const char* sourceText)
{
    return QCoreApplication::translate("TrendWindow", sourceText);
}
} // namespace

SgitemTrendWindowAdapter::SgitemTrendWindowAdapter(int sensorType)
    : sensorType_(sensorType)
{
}

TrendDisplaySpec SgitemTrendWindowAdapter::DisplaySpec() const
{
    TrendDisplaySpec spec;
    spec.primary.label = QStringLiteral("C");
    if (sensorType_ == FLAG_CO_TYPE)
        spec.primary.units = QStringLiteral("ppm");
    else
        spec.primary.units = QStringLiteral("vol.%");

    spec.secondary.label = QStringLiteral("U");
    spec.secondary.units = QStringLiteral("V");
    spec.secondary.axis = TrendAxisSpec{
        0.0,
        5.0,
        0.25,
        1.0
    };
    return spec;
}

QString SgitemTrendWindowAdapter::BuildWindowTitle(int deviceAddr, uint deviceSerial) const
{
    if (deviceSerial > 0)
        return trTrend("Тренд датчика #%1 (SN %2)").arg(deviceAddr).arg(deviceSerial);
    return trTrend("Тренд датчика #%1").arg(deviceAddr);
}

QString SgitemTrendWindowAdapter::ExportDefaultFileName(int deviceAddr, uint deviceSerial) const
{
    return app::ui::services::TrendCsvExporter::DefaultFileName(deviceAddr, sensorType_, deviceSerial);
}

bool SgitemTrendWindowAdapter::ExportSamples(const QVector<TrendSample>& samples, const QString& filePath) const
{
    return app::ui::services::TrendCsvExporter::Export(samples, filePath);
}

void SgitemTrendWindowAdapter::AppendEvents(QVector<TrendEventPoint>& events, const TrendInputSample& sample)
{
    sensorType_ = sample.sampleKind;
    const auto newEvents = eventDetector_.Detect(sample.stateFlags, sample.time, sample.primaryValue);
    for (const auto& eventPoint : newEvents)
        events.push_back(eventPoint);
}
} // namespace app::ui::trend
