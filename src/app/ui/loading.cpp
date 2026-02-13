#include "app/ui/loading.h"
#include "ui_loading.h"

namespace app::ui
{
Loading::Loading(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::Loading)
{
    ui->setupUi(this);

    QMovie *movie = new QMovie(":/icons/rolling.gif");
    ui->gifLabel->setMovie(movie);
    movie->start();
}

//Loading::

Loading::~Loading()
{
    //delete movie;
    delete ui;
}
} // namespace app::ui

