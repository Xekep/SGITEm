#ifndef APP_CORE_MAINWINDOWSETTINGS_H
#define APP_CORE_MAINWINDOWSETTINGS_H

class QPoint;
class QWidget;

namespace app::core
{
class MainWindowSettings
{
public:
    void Restore(QWidget& window) const;
    void Save(const QWidget& window) const;
};
} // namespace app::core

#endif // APP_CORE_MAINWINDOWSETTINGS_H
