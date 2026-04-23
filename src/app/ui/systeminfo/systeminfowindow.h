#ifndef APP_UI_SYSTEMINFO_SYSTEMINFOWINDOW_H
#define APP_UI_SYSTEMINFO_SYSTEMINFOWINDOW_H

#include <QMainWindow>

class QTableWidget;
class QPoint;

namespace app::ui::systeminfo
{
class SystemInfoWindow final : public QMainWindow
{
    Q_OBJECT

public:
    enum class ContextAction
    {
        ResetCalibration,
        ResetCounters,
        ResetSensorResource
    };
    Q_ENUM(ContextAction)

    explicit SystemInfoWindow(int absoluteAddr, QWidget* parent = nullptr);
    ~SystemInfoWindow() override = default;

    int address() const noexcept { return absoluteAddr; }
    QTableWidget* table() const noexcept { return tableWidget; }
    void setDeviceSerial(uint serial);
    void setActionPermissions(bool allowResetCalibration, bool allowResetCounters, bool allowResetSensorResource);

private:
    void showContextMenuForRow(int row, const QPoint& globalPos);
    void showTableContextMenu(const QPoint& pos);
    void showVerticalHeaderContextMenu(const QPoint& pos);

    int absoluteAddr = 0;
    QTableWidget* tableWidget = nullptr;
    bool allowResetCalibrationAction = false;
    bool allowResetCountersAction = false;
    bool allowResetSensorResourceAction = false;

signals:
    void contextActionRequested(int absoluteAddr, app::ui::systeminfo::SystemInfoWindow::ContextAction action);
};
} // namespace app::ui::systeminfo

#endif // APP_UI_SYSTEMINFO_SYSTEMINFOWINDOW_H

