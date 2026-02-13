#ifndef SETTINGSWINDOW_H
#define SETTINGSWINDOW_H

#include <QMainWindow>
#include <QPushButton>
#include <QSerialPortInfo>
#include "app/core/settings.h"
#include "app/core/activate.h"

namespace Ui {
class SettingsWindow;
}

namespace app::ui
{
class SettingsWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit SettingsWindow(QWidget *parent = nullptr);
    ~SettingsWindow();

private:
    Ui::SettingsWindow *ui;

private slots:
    void okayButton();
    void cancelButton();
};
} // namespace app::ui

#endif // SETTINGSWINDOW_H

