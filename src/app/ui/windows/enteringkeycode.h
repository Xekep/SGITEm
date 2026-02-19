#ifndef ENTERINGKEYCODE_H
#define ENTERINGKEYCODE_H

#include <QDialog>
#include <QMessageBox>
#include "app/core/activate.h"

namespace Ui {
class EnteringKeyCode;
}

namespace app::ui
{
class EnteringKeyCode : public QDialog
{
    Q_OBJECT

public:
    explicit EnteringKeyCode(QWidget *parent = 0);
    ~EnteringKeyCode();

private:
    Ui::EnteringKeyCode *ui;

signals:
    void registered();

public slots:
    void registerButton();
};
} // namespace app::ui

#endif // ENTERINGKEYCODE_H

