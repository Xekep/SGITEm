#pragma once

#include <QWidget>

namespace app::ui::windowchrome
{
inline void applyNoMaximizeButtons(QWidget* widget, bool allowMinimize)
{
    if (widget == nullptr)
        return;

    Qt::WindowFlags flags = widget->windowFlags();
    flags |= Qt::CustomizeWindowHint;
    flags |= Qt::WindowTitleHint;
    flags |= Qt::WindowSystemMenuHint;
    flags |= Qt::WindowCloseButtonHint;

    flags &= ~Qt::WindowMaximizeButtonHint;
    flags &= ~Qt::WindowMinMaxButtonsHint;

    if (allowMinimize)
        flags |= Qt::WindowMinimizeButtonHint;
    else
        flags &= ~Qt::WindowMinimizeButtonHint;

    widget->setWindowFlags(flags);
    widget->setWindowState(widget->windowState() & ~Qt::WindowMaximized);
}
} // namespace app::ui::windowchrome
