#ifndef ABOUTWINDOW_H
#define ABOUTWINDOW_H

#include <QtCore>
#include <QMainWindow>

namespace Ui {
class AboutWindow;
}

namespace app::ui
{
class AboutWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit AboutWindow(QWidget *parent = nullptr);
    ~AboutWindow();

private:
    Ui::AboutWindow *ui;
};
} // namespace app::ui

#endif // ABOUTWINDOW_H

