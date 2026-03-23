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
class LicenseWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit LicenseWindow(app::core::Activate& activate, QWidget *parent = nullptr);
    ~LicenseWindow();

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


