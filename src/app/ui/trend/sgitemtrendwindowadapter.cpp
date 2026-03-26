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

QString SgitemTrendWindowAdapter::PrimaryUnits() const
{
    if (sensorType_ == FLAG_CO_TYPE)
        return QStringLiteral("ppm");
    return QStringLiteral("vol.%");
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
