#include "app/core/mainwindowsettings.h"

#include <algorithm>

#include <QGuiApplication>
#include <QPoint>
#include <QScreen>
#include <QSettings>
#include <QWidget>

namespace app::core
{
namespace
{
constexpr const char* kSettingsFile = "settings.ini";
constexpr const char* kMainGroup = "MAIN";
constexpr const char* kHeightKey = "MainWindowHeight";
constexpr const char* kPosKey = "MainWindowPos";
}

void MainWindowSettings::Restore(QWidget& window) const
{
    QSettings settings(QString::fromLatin1(kSettingsFile), QSettings::IniFormat);
    settings.beginGroup(QString::fromLatin1(kMainGroup));
    const int savedHeight = settings.value(QString::fromLatin1(kHeightKey), window.height()).toInt();
    const QPoint savedPos = settings.value(QString::fromLatin1(kPosKey), window.pos()).toPoint();
    settings.endGroup();

    window.resize(window.width(), std::max(window.minimumHeight(), savedHeight));

    const auto screens = QGuiApplication::screens();
    const bool posVisibleOnAnyScreen = std::any_of(
        screens.cbegin(),
        screens.cend(),
        [&savedPos](const QScreen* screen) {
            return screen != nullptr && screen->availableGeometry().contains(savedPos);
        });
    if (posVisibleOnAnyScreen)
        window.move(savedPos);
}

void MainWindowSettings::Save(const QWidget& window) const
{
    QSettings settings(QString::fromLatin1(kSettingsFile), QSettings::IniFormat);
    settings.beginGroup(QString::fromLatin1(kMainGroup));
    settings.setValue(QString::fromLatin1(kHeightKey), window.height());
    settings.setValue(QString::fromLatin1(kPosKey), window.pos());
    settings.endGroup();
    settings.sync();
}
} // namespace app::core
