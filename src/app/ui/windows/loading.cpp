#include "app/ui/windows/loading.h"
#include "ui_loading.h"

namespace app::ui
{
Loading::Loading(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::Loading)
{
    ui->setupUi(this);

    QMovie *movie = new QMovie(":/icons/rolling.gif", QByteArray(), ui->gifLabel);
    ui->gifLabel->setMovie(movie);
    movie->start();
}

//Loading::

Loading::~Loading()
{
    delete ui;
}
} // namespace app::ui


