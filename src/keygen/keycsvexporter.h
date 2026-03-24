#ifndef KEYCSVEXPORTER_H
#define KEYCSVEXPORTER_H

#include <vector>

#include <QString>
#include <QVector>

namespace app::keygen
{
struct KeyInfo;

class KeyCsvExporter
{
public:
    static QString BuildOptionsSummary(const KeyInfo& key);
    static bool Export(const QString& filePath,
                       const std::vector<KeyInfo>& keys,
                       const QVector<int>& sourceRows,
                       QString* error = nullptr);
};
} // namespace app::keygen

#endif // KEYCSVEXPORTER_H
