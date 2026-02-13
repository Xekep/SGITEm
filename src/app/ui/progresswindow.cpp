#include "app/ui/progresswindow.h"
#include "ui_progresswindow.h"

namespace app::ui
{
//extern Serial serial;

progresswindow::progresswindow(QString title, int q, QWidget *parent) :
    QDialog(parent, Qt::Window | Qt::WindowTitleHint | Qt::CustomizeWindowHint),
    ui(new Ui::progresswindow)
{
    ui->setupUi(this);
    setFixedSize(size());
    setWindowFlag(Qt::WindowMaximizeButtonHint, false);
    ui->progressBar->setMaximum(q);
    setWindowTitle(title);
    connect(parent, SIGNAL(endDataSending()), SLOT(endDataSending()));
    connect(parent, SIGNAL(dataSent(QString, bool)), SLOT(dataSent(QString, bool)));
    connect(ui->pushButton, SIGNAL(clicked()), SLOT(close()));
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

void progresswindow::dataSent(QString text, bool success)
{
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

void progresswindow::endDataSending()
{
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


