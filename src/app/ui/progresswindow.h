#ifndef PROGRESSWINDOW_H
#define PROGRESSWINDOW_H

#include <QDialog>
#include <QTimer>
#include "protocol/sgitemprotocol.h"

namespace Ui {
class progresswindow;
}

namespace app::ui
{
class progresswindow : public QDialog
{
    Q_OBJECT

public:
    explicit progresswindow(QString title, int q, QWidget *parent = 0);
    ~progresswindow();

private:
    Ui::progresswindow *ui;
    bool canClose = false;
    uint countdown = 3;
    void reject();
    void timerEvent(QTimerEvent *e);

public slots:
    void dataSent(QString text, bool success);
    void endDataSending();
};
} // namespace app::ui

#endif // PROGRESSWINDOW_H
