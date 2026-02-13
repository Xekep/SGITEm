#ifndef APP_UI_SYSTEMINFO_SYSTEMINFOWINDOW_H
#define APP_UI_SYSTEMINFO_SYSTEMINFOWINDOW_H

#include <QMainWindow>

class QTableWidget;

namespace app::ui::systeminfo
{
class SystemInfoWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit SystemInfoWindow(int absoluteAddr, QWidget* parent = nullptr);
    ~SystemInfoWindow() override = default;

    int address() const noexcept { return absoluteAddr; }
    QTableWidget* table() const noexcept { return tableWidget; }
    void setDeviceSerial(uint serial);

private:
    int absoluteAddr = 0;
    QTableWidget* tableWidget = nullptr;
};
} // namespace app::ui::systeminfo

#endif // APP_UI_SYSTEMINFO_SYSTEMINFOWINDOW_H
