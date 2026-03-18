#ifndef SETTINGSWINDOW_H
#define SETTINGSWINDOW_H

#include <QMainWindow>
#include "app/core/settings.h"
#include <QPushButton>
#include <QSerialPortInfo>

namespace Ui {
class SettingsWindow;
}

namespace app::ui
{
class SettingsWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit SettingsWindow(app::core::Settings* settings, QWidget *parent = nullptr);
    ~SettingsWindow();

private:
    Ui::SettingsWindow *ui;
    app::core::Settings* settings = nullptr;

private slots:
    void okayButton();
    void cancelButton();
};
} // namespace app::ui

#endif // SETTINGSWINDOW_H

