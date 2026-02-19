#ifndef LOADING_H
#define LOADING_H

#include <QWidget>
#include <QLabel>
#include <QMovie>

namespace Ui {
class Loading;
}

namespace app::ui
{
class Loading : public QWidget
{
    Q_OBJECT

public:
    explicit Loading(QWidget *parent = 0);
    ~Loading();

private:
    Ui::Loading *ui;
};
} // namespace app::ui

#endif // LOADING_H
