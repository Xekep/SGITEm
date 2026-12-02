#include "app/ui/windows/progresswindow.h"
#include "ui_progresswindow.h"

namespace app::ui
{
progresswindow::progresswindow(const app::presentation::models::OperationFeedback& feedback,
                               const QString& title, int total, int operationId, QWidget* parent) :
    QDialog(parent, Qt::Window | Qt::WindowTitleHint | Qt::CustomizeWindowHint | Qt::WindowCloseButtonHint),
    ui(new Ui::progresswindow)
{
    this->operationId = operationId;
    ui->setupUi(this);
    setFixedSize(size());
    setWindowFlag(Qt::WindowMaximizeButtonHint, false);
    ui->progressBar->setMaximum(total);
    setWindowTitle(title);
    connect(&feedback, &app::presentation::models::OperationFeedback::progressFinished,
            this, &progresswindow::endDataSending);
    connect(&feedback, &app::presentation::models::OperationFeedback::resultReported,
            this, &progresswindow::dataSent);
    connect(&feedback, &app::presentation::models::OperationFeedback::operationCanceled,
            this, [this](int id, const QString& reason) {
                dataSent(id, reason, false);
                endDataSending(id);
            });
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
    if (signalOperationId != operationId || canClose)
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
    if (signalOperationId != operationId || canClose)
        return;

    ui->pushButton->setEnabled(true);
    canClose = true;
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



