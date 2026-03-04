#include "app/ui/windows/loadingwindow.h"
#include "app/ui/windows/mainwindow.h"
#include "ui_loadingwindow.h"

namespace app::ui
{
LoadingWindow::LoadingWindow(int operationId, QWidget *parent) :
    QDialog(parent, Qt::Window | Qt::WindowTitleHint | Qt::CustomizeWindowHint),
    ui(new Ui::LoadingWindow)
{
    this->operationId = operationId;
    ui->setupUi(this);
    setFixedSize(size());
    setWindowFlag(Qt::WindowMaximizeButtonHint, false);
    if (auto* mw = qobject_cast<MainWindow*>(parent))
        connect(mw, &MainWindow::verifyData, this, &LoadingWindow::verifyData);
    connect(ui->pushButton, &QPushButton::clicked, this, &LoadingWindow::close);
    setAttribute(Qt::WA_DeleteOnClose);

    movie = new QMovie(":/icons/rolling.gif");
    ui->imgLabel->setMovie(movie);
    movie->start();
}

void LoadingWindow::reject()
{
    if(canClose)
        QDialog::reject();
}

void LoadingWindow::timerEvent(QTimerEvent *e)
{
    if(--countdown >= 1)
        ui->pushButton->setText("OK (" + QString::number(countdown) + ")");
    else
        close();
}


void LoadingWindow::verifyData(int signalOperationId, bool success)
{
    if (signalOperationId != operationId)
        return;

    canClose = true;
    setWindowFlags(windowFlags() | Qt::WindowCloseButtonHint);
    show();
    ui->pushButton->setEnabled(true);
    startTimer(1000);
    ui->imgLabel->clear();
    int w = ui->imgLabel->width();
    int h = ui->imgLabel->height();
    if(success)
    {
        QPixmap pixmapTarget = QPixmap(":/icons/ok.png").scaled(w, h, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        ui->imgLabel->setPixmap(pixmapTarget);
        ui->textLabel->setText(QString::fromUtf8(u8"Подтверждение пришло"));
    }
    else
    {
        QPixmap pixmapTarget = QPixmap(":/icons/error.png").scaled(w, h, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        ui->imgLabel->setPixmap(pixmapTarget);
        ui->textLabel->setText(QString::fromUtf8(u8"Ответ так и не пришел!"));
    }
}

LoadingWindow::~LoadingWindow()
{
    delete movie;
    delete ui;
}
} // namespace app::ui



