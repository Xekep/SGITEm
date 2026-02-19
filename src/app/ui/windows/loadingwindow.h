#ifndef LOADINGWINDOW_H
#define LOADINGWINDOW_H

#include <QDialog>
#include <QSvgRenderer>
#include <QMovie>

namespace Ui {
class LoadingWindow;
}

namespace app::ui
{
class LoadingWindow : public QDialog
{
    Q_OBJECT

public:
    explicit LoadingWindow(QWidget *parent = 0);
    ~LoadingWindow();

private:
    Ui::LoadingWindow *ui;
    QMovie* movie;
    void reject();
    bool canClose = false;
    uint countdown = 3;
    void timerEvent(QTimerEvent *e);

public slots:
    void verifyData(bool success);
};
} // namespace app::ui

#endif // LOADINGWINDOW_H
