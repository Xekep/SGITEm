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
                                                   const protocol::model::SgitemData& data,
                                                   const device::DeviceCapabilities& caps,
                                                   const QString& protocolName) const
{
    app::presentation::presenters::SystemInfoTablePresenter::Populate(table, data, caps, protocolName);
}

void DeviceWindowsFeature::ClearSystemInfoTable(QTableWidget* table) const
{
    app::presentation::presenters::SystemInfoTablePresenter::Clear(table);
}

void DeviceWindowsFeature::ShowSystemInfoForRow(const ShowSystemInfoContext& context)
{
    if (!context.hasAccess || context.row < 0 || context.row >= context.workDeviceCount)
        return;

    const int absoluteAddr = context.baseAddr + context.row;
    auto* window = EnsureSystemInfoWindow(absoluteAddr, context.parent, context.onAction);
    window->setActionPermissions(
        context.allowResetCalibration,
        context.allowResetCounters,
        context.allowResetSensorResource);

    auto data = context.dataAt ? context.dataAt(context.row) : nullptr;
    if (data != nullptr)
    {
        UpdateSystemInfoWindow(
            absoluteAddr,
            *data,
            context.capabilitiesAt ? context.capabilitiesAt(context.row) : device::DeviceCapabilities{},
            context.protocolNameAt ? context.protocolNameAt(context.row) : QStringLiteral("UNKNOWN"));
    }
    else
    {
        ClearSystemInfoWindow(absoluteAddr);
    }

    window->show();
    window->raise();
    window->activateWindow();
}

void DeviceWindowsFeature::SyncSystemInfoPermissions(const SyncSystemInfoPermissionsContext& context)
{
    const auto addresses = OpenSystemInfoAddresses();
    for (const int absoluteAddr : addresses)
    {
        auto* window = SystemInfoWindowAt(absoluteAddr);
        if (window == nullptr)
            continue;

        const bool inRange = context.isAbsoluteAddrInRange && context.isAbsoluteAddrInRange(absoluteAddr);
        window->setActionPermissions(
            inRange && context.allowResetCalibration,
            inRange && context.allowResetCounters,
            inRange && context.allowResetSensorResource);
    }
}

void DeviceWindowsFeature::UpdateSystemInfoWindow(int absoluteAddr,
                                                  const protocol::model::SgitemData& data,
                                                  const device::DeviceCapabilities& caps,
                                                  const QString& protocolName)
{
    auto* window = SystemInfoWindowAt(absoluteAddr);
    if (window == nullptr || window->table() == nullptr)
        return;

    PopulateSystemInfoTable(window->table(), data, caps, protocolName);
    window->setDeviceSerial(data.Snum);
}

void DeviceWindowsFeature::ClearSystemInfoWindow(int absoluteAddr)
{
    auto* window = SystemInfoWindowAt(absoluteAddr);
    if (window == nullptr || window->table() == nullptr)
        return;

    ClearSystemInfoTable(window->table());
}

void DeviceWindowsFeature::CloseAll()
{
    controller_.CloseAll();
}
} // namespace app::features::devicewindows

