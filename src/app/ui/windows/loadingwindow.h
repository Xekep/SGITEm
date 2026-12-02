#ifndef LOADINGWINDOW_H
#define LOADINGWINDOW_H

#include <QDialog>
#include "app/presentation/models/operationfeedback.h"

namespace Ui {
class LoadingWindow;
}

namespace app::ui
{
namespace widgets
{
class LoadingIndicatorWidget;
}

class LoadingWindow : public QDialog
{
    Q_OBJECT

public:
    LoadingWindow(const app::presentation::models::OperationFeedback& feedback,
                  int operationId, QWidget* parent = nullptr);
    ~LoadingWindow();

private:
    Ui::LoadingWindow *ui;
    widgets::LoadingIndicatorWidget* indicator_ = nullptr;
    int operationId = 0;
    void reject();
    bool canClose = false;
    uint countdown = 3;
    void timerEvent(QTimerEvent *e);

public slots:
    void verifyData(int signalOperationId, bool success);
};
} // namespace app::ui

#endif // LOADINGWINDOW_H
