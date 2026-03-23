#ifndef LICENSEWINDOW_H
#define LICENSEWINDOW_H

#include <QtCore>
#include <QMainWindow>
#include "app/core/activate.h"

namespace Ui {
class LicenseWindow;
}

namespace app::ui
{
class ActivationWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ActivationWindow(app::core::Activate& activate, QWidget *parent = nullptr);
    ~ActivationWindow();

private slots:
    void deleteActivationKey();

signals:
    void activationStateChanged();

private:
    Ui::LicenseWindow *ui;
    app::core::Activate& activate_;
};
} // namespace app::ui

#endif // LICENSEWINDOW_H

