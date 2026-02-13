#include "app/ui/aboutwindow.h"
#include "ui_aboutwindow.h"
#include "build_version.h"

namespace app::ui
{
extern app::core::Activate& activate;

AboutWindow::AboutWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::AboutWindow)
{
    ui->setupUi(this);


    setFixedSize(size());
    setWindowFlags(windowFlags() & ~Qt::WindowMinMaxButtonsHint);
    setAttribute(Qt::WA_DeleteOnClose);
    ui->labelInfo->setText(ui->labelInfo->text()
                           .arg(VERSION_MAJOR)
                           .arg(VERSION_MINOR)
                           .arg(VERSION_MICRO)
                           .arg(VERSION_BUILD));

    connect(ui->okayButton, &QPushButton::clicked, this, &AboutWindow::close);
}

AboutWindow::~AboutWindow()
{
    delete ui;
}
} // namespace app::ui



