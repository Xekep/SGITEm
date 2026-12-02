#ifndef PROGRESSWINDOW_H
#define PROGRESSWINDOW_H

#include <QDialog>
#include "app/presentation/models/operationfeedback.h"

namespace Ui {
class progresswindow;
}

namespace app::ui
{
class progresswindow : public QDialog
{
    Q_OBJECT

public:
    progresswindow(const app::presentation::models::OperationFeedback& feedback,
                   const QString& title, int total, int operationId, QWidget* parent = nullptr);
    ~progresswindow();

private:
    Ui::progresswindow *ui;
    int operationId = 0;
    bool canClose = false;
    uint countdown = 3;
    void reject();
    void timerEvent(QTimerEvent *e);

public slots:
    void dataSent(int signalOperationId, QString text, bool success);
    void endDataSending(int signalOperationId);
};
} // namespace app::ui

#endif // PROGRESSWINDOW_H
