#include "app/ui/windows/enteringkeycode.h"
#include "app/ui/windows/mainwindow.h"
#include "ui_enteringkeycode.h"
#include <QMetaObject>

namespace app::ui
{
extern app::core::Activate& activate;

EnteringKeyCode::EnteringKeyCode(QWidget *parent) :
    QDialog(parent, Qt::Window | Qt::WindowTitleHint | Qt::CustomizeWindowHint | Qt::WindowCloseButtonHint),
    ui(new Ui::EnteringKeyCode)
{
    ui->setupUi(this);
    setFixedSize(size());
    setWindowFlag(Qt::WindowMaximizeButtonHint, false);

    QFont font;
    font.setFamily("Courier");
    font.setStyleHint(QFont::Monospace);
    font.setFixedPitch(true);
    font.setPixelSize(ui->keyEdit->width()/65*5/3);

    ui->keyEdit->setFont(font);
    ui->keyEdit->setPlaceholderText(QString::fromUtf8(u8"Поле для ключа продукта"));

    ui->hwidEdit->setToolTip(QString::fromUtf8(u8"ID машины"));

    connect(ui->hwidEdit, &QLineEdit::cursorPositionChanged,
    [this]() {
        ui->hwidEdit->selectAll();
    });

    connect(ui->registerButton, &QPushButton::clicked, this, &EnteringKeyCode::registerButton);
    if (auto* mw = qobject_cast<MainWindow*>(parent))
    {
        connect(this, &EnteringKeyCode::registered, mw, [mw]() {
            QMetaObject::invokeMethod(mw, "registered");
        });
    }
    ui->hwidEdit->setText(QString(activate.GetHWID().toHex()));
}

EnteringKeyCode::~EnteringKeyCode()
{
    delete ui;
}

void EnteringKeyCode::registerButton()
{
    if(!activate.ActivateKey(ui->keyEdit->toPlainText()))
    {
        QMessageBox::warning(this,
                             QString::fromUtf8(u8"Активация продукта"),
                             QString::fromUtf8(u8"Некорректный ключ продукта.\nПожалуйста, свяжитесь с нами по электронной почте pio@ite.spb.ru, для анализа проблемы."),
                                        QMessageBox::Ok);
    }
    else
    {
        emit registered();
        close();
    }
}
} // namespace app::ui





