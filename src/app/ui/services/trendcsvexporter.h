#ifndef APP_UI_SERVICES_TRENDCSVEXPORTER_H
#define APP_UI_SERVICES_TRENDCSVEXPORTER_H

#include <QString>
#include <QVector>

#include <cstdint>

#include "app/ui/trend/trendwindow.h"

namespace app::ui::services
{
class TrendCsvExporter
{
public:
    static QString DefaultFileName(int deviceAddr, int sensorType, uint serial);
    static bool Export(const QVector<app::ui::trend::TrendSample>& samples, const QString& filePath);
};
} // namespace app::ui::services

#endif // APP_UI_SERVICES_TRENDCSVEXPORTER_H
