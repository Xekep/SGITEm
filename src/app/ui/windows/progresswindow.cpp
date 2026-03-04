#include "app/ui/windows/progresswindow.h"
#include "app/ui/windows/mainwindow.h"
#include "ui_progresswindow.h"

namespace app::ui
{
//extern Serial serial;

progresswindow::progresswindow(QString title, int q, int operationId, QWidget *parent) :
    QDialog(parent, Qt::Window | Qt::WindowTitleHint | Qt::CustomizeWindowHint),
    ui(new Ui::progresswindow)
{
    this->operationId = operationId;
    ui->setupUi(this);
    setFixedSize(size());
    setWindowFlag(Qt::WindowMaximizeButtonHint, false);
    ui->progressBar->setMaximum(q);
    setWindowTitle(title);
    if (auto* mw = qobject_cast<MainWindow*>(parent))
    {
        connect(mw, &MainWindow::endDataSending, this, &progresswindow::endDataSending);
        connect(mw, &MainWindow::dataSent, this, &progresswindow::dataSent);
    }
    connect(ui->pushButton, &QPushButton::clicked, this, &progresswindow::close);
    setAttribute(Qt::WA_DeleteOnClose);
}

progresswindow::~progresswindow()
{
    delete ui;
}

void progresswindow::reject()
{
    if(canClose)
        this->QDialog::reject();
}

void progresswindow::dataSent(int signalOperationId, QString text, bool success)
{
    if (signalOperationId != operationId)
        return;

    auto* list = ui->listWidget;
    ui->progressBar->setValue(ui->progressBar->value() + 1);
    if (success)
    {
        list->addItem(text);
        list->item(list->count() - 1)->setBackground(Qt::green);
    }
    else
    {
        list->addItem(text);
        list->item(list->count() - 1)->setBackground(Qt::red);
    }
}

void progresswindow::endDataSending(int signalOperationId)
{
    if (signalOperationId != operationId)
        return;

    ui->pushButton->setEnabled(true);
    canClose = true;
    setWindowFlags(windowFlags() | Qt::WindowCloseButtonHint);
    show();
    startTimer(1000);
}

void progresswindow::timerEvent(QTimerEvent *e)
{
    if(--countdown >= 1)
        ui->pushButton->setText("OK (" + QString::number(countdown) + ")");
    else
        close();
}
} // namespace app::ui



