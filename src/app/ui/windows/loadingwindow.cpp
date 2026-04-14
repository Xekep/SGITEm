#include "app/ui/windows/loadingwindow.h"
#include "app/ui/widgets/loadingindicatorwidget.h"
#include "app/ui/windows/mainwindow.h"
#include "ui_loadingwindow.h"
#include "app/core/utf8text.h"

namespace app::ui
{
namespace
{
QString loadingResultText(bool success)
{
    return success ? app::core::utf8::u8s(u8"Подтверждение пришло")
                   : app::core::utf8::u8s(u8"Ответ так и не пришел!");
}

QString loadingResultIconPath(bool success)
{
    return success ? QStringLiteral(":/icons/ok.png")
                   : QStringLiteral(":/icons/error.png");
}
} // namespace

LoadingWindow::LoadingWindow(int operationId, QWidget *parent) :
    QDialog(parent, Qt::Window | Qt::WindowTitleHint | Qt::CustomizeWindowHint | Qt::WindowCloseButtonHint),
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

    indicator_ = new app::ui::widgets::LoadingIndicatorWidget(ui->indicatorHost);
    indicator_->setGeometry(ui->indicatorHost->rect());
    indicator_->show();
}

void LoadingWindow::reject()
{
    if(canClose)
        QDialog::reject();
}

void LoadingWindow::timerEvent(QTimerEvent *e)
{
    if(--countdown >= 1)
        ui->pushButton->setText(app::core::utf8::u8s(u8"OK (%1)").arg(countdown));
    else
        close();
}


void LoadingWindow::verifyData(int signalOperationId, bool success)
{
    if (signalOperationId != operationId)
        return;

    canClose = true;
    ui->pushButton->setEnabled(true);
    startTimer(1000);
    int w = ui->indicatorHost->width();
    int h = ui->indicatorHost->height();
    QPixmap pixmapTarget = QPixmap(loadingResultIconPath(success)).scaled(w, h, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    if (indicator_ != nullptr)
        indicator_->showPixmap(pixmapTarget);
    ui->textLabel->setText(loadingResultText(success));
}

LoadingWindow::~LoadingWindow()
{
    delete ui;
}
} // namespace app::ui



