#pragma once

#include <QGuiApplication>
#include <QPointer>
#include <QRect>
#include <QScreen>
#include <QTimer>
#include <QWidget>

namespace app::ui::windowchrome
{
class VerticalMaximizeController
{
public:
    bool HandleNativeEvent(QWidget& window, void* message, qintptr* result);
    void TrackGeometry(QWidget& window);

private:
#ifdef Q_OS_WIN
    QRect restoreFrame_;
    bool verticallyMaximized_ = false;
    bool applying_ = false;
#endif
};

inline void applyWindowButtons(QWidget* widget, bool allowMinimize, bool allowMaximize)
{
    if (widget == nullptr)
        return;

    Qt::WindowFlags flags = widget->windowFlags();
    flags |= Qt::CustomizeWindowHint;
    flags |= Qt::WindowTitleHint;
    flags |= Qt::WindowSystemMenuHint;
    flags |= Qt::WindowCloseButtonHint;

    flags &= ~Qt::WindowMinMaxButtonsHint;

    if (allowMaximize)
        flags |= Qt::WindowMaximizeButtonHint;
    else
        flags &= ~Qt::WindowMaximizeButtonHint;

    if (allowMinimize)
        flags |= Qt::WindowMinimizeButtonHint;
    else
        flags &= ~Qt::WindowMinimizeButtonHint;

    if (allowMinimize || allowMaximize)
        flags |= Qt::WindowMinMaxButtonsHint;

    widget->setWindowFlags(flags);
    if (!allowMaximize)
        widget->setWindowState(widget->windowState() & ~Qt::WindowMaximized);
}

inline void applyNoMaximizeButtons(QWidget* widget, bool allowMinimize)
{
    applyWindowButtons(widget, allowMinimize, false);
}

inline QRect referenceGeometry(QWidget* widget, QWidget* parent)
{
    if (parent != nullptr)
    {
        QWidget* referenceWindow = parent->window();
        if (referenceWindow != nullptr)
        {
            const QRect geometry = referenceWindow->frameGeometry();
            if (geometry.isValid() && !geometry.isEmpty())
                return geometry;
        }
    }

    QScreen* screen = widget != nullptr ? widget->screen() : nullptr;
    if (screen == nullptr && parent != nullptr)
        screen = parent->screen();
    if (screen == nullptr)
        screen = QGuiApplication::primaryScreen();
    return screen != nullptr ? screen->availableGeometry() : QRect{};
}

inline void centerOverParent(QWidget* widget, QWidget* parent)
{
    if (widget == nullptr)
        return;

    const QRect reference = referenceGeometry(widget, parent);
    if (!reference.isValid() || reference.isEmpty())
        return;

    QRect target = widget->frameGeometry();
    if (!target.isValid() || target.isEmpty())
        target = QRect(QPoint(0, 0), widget->sizeHint().expandedTo(widget->size()));
    if (!target.isValid() || target.isEmpty())
        target = QRect(QPoint(0, 0), widget->size());
    if (!target.isValid() || target.isEmpty())
        return;

    target.moveCenter(reference.center());
    widget->move(target.topLeft());
}

inline void showCenteredOverParent(QWidget* widget, QWidget* parent)
{
    if (widget == nullptr)
        return;

    widget->show();
    const QPointer<QWidget> guardedWidget(widget);
    const QPointer<QWidget> guardedParent(parent);
    QTimer::singleShot(0, widget, [guardedWidget, guardedParent]() {
        if (guardedWidget == nullptr)
            return;
        centerOverParent(guardedWidget, guardedParent);
        guardedWidget->raise();
        guardedWidget->activateWindow();
    });
}
} // namespace app::ui::windowchrome
