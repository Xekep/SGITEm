#include "app/features/devicewindows/devicewindowsfeature.h"

#include <QTableWidget>

#include "app/presentation/presenters/systeminfotablepresenter.h"

namespace app::features::devicewindows
{
app::ui::trend::TrendWindow* DeviceWindowsFeature::EnsureTrendWindow(int absoluteAddr, int sensorType)
{
    return controller_.EnsureTrendWindow(absoluteAddr, sensorType);
}

app::ui::trend::TrendWindow* DeviceWindowsFeature::TrendWindowAt(int absoluteAddr) const
{
    return controller_.TrendWindowAt(absoluteAddr);
}

app::ui::systeminfo::SystemInfoWindow* DeviceWindowsFeature::EnsureSystemInfoWindow(
    int absoluteAddr,
    QWidget* parent,
    const SystemInfoActionHandler& onAction)
{
    return controller_.EnsureSystemInfoWindow(absoluteAddr, parent, onAction);
}

app::ui::systeminfo::SystemInfoWindow* DeviceWindowsFeature::SystemInfoWindowAt(int absoluteAddr) const
{
    return controller_.SystemInfoWindowAt(absoluteAddr);
}

QList<int> DeviceWindowsFeature::OpenSystemInfoAddresses() const
{
    return controller_.OpenSystemInfoAddresses();
}

void DeviceWindowsFeature::PopulateSystemInfoTable(QTableWidget* table,
                                                   const domain::SgitemData& data,
                                                   const device::DeviceCapabilities& caps,
                                                   const QString& protocolName) const
{
    app::presentation::presenters::SystemInfoTablePresenter::Populate(table, data, caps, protocolName);
}

void DeviceWindowsFeature::ClearSystemInfoTable(QTableWidget* table) const
{
    app::presentation::presenters::SystemInfoTablePresenter::Clear(table);
}

void DeviceWindowsFeature::CloseAll()
{
    controller_.CloseAll();
}
} // namespace app::features::devicewindows
