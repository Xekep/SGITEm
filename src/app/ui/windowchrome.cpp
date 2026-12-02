#include "app/ui/windowchrome.h"

#ifdef Q_OS_WIN
#include <QScopedValueRollback>

#include <algorithm>
#include <windows.h>
#endif

namespace app::ui::windowchrome
{
#ifdef Q_OS_WIN
namespace
{
QRect frameFor(HWND window)
{
    RECT frame{};
    if (window == nullptr || !::GetWindowRect(window, &frame))
        return {};
    return QRect(frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top);
}

QRect workAreaFor(HWND window)
{
    const auto monitor = ::MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (monitor == nullptr || !::GetMonitorInfoW(monitor, &info))
        return {};
    const auto& area = info.rcWork;
    return QRect(area.left, area.top, area.right - area.left, area.bottom - area.top);
}

void setFrame(HWND window, const QRect& frame)
{
    if (window != nullptr && frame.isValid())
        ::SetWindowPos(window, nullptr, frame.x(), frame.y(), frame.width(), frame.height(),
                       SWP_NOZORDER | SWP_NOACTIVATE);
}
}
#endif

bool VerticalMaximizeController::HandleNativeEvent(QWidget& window, void* message, qintptr* result)
{
#ifdef Q_OS_WIN
    if (message == nullptr || applying_)
        return false;
    const auto* event = static_cast<MSG*>(message);
    if (event->message != WM_SYSCOMMAND)
        return false;

    const auto command = static_cast<UINT>(event->wParam) & 0xFFF0u;
    if (command == SC_MAXIMIZE || (command == SC_RESTORE && verticallyMaximized_))
    {
        const auto hwnd = HWND(window.winId());
        const QScopedValueRollback applying(applying_, true);
        if (verticallyMaximized_)
        {
            setFrame(hwnd, restoreFrame_);
            verticallyMaximized_ = false;
        }
        else
        {
            restoreFrame_ = frameFor(hwnd);
            const auto area = workAreaFor(hwnd);
            if (restoreFrame_.isValid() && area.isValid())
            {
                const int width = std::min(restoreFrame_.width(), area.width());
                const int left = std::clamp(restoreFrame_.left(), area.left(), area.right() - width + 1);
                setFrame(hwnd, {left, area.top(), width, area.height()});
                verticallyMaximized_ = true;
            }
        }
        if (result != nullptr)
            *result = 0;
        return true;
    }
#else
    Q_UNUSED(window);
    Q_UNUSED(message);
    Q_UNUSED(result);
#endif
    return false;
}

void VerticalMaximizeController::TrackGeometry(QWidget& window)
{
#ifdef Q_OS_WIN
    if (!verticallyMaximized_ && !applying_)
        restoreFrame_ = frameFor(HWND(window.winId()));
#else
    Q_UNUSED(window);
#endif
}
} // namespace app::ui::windowchrome
