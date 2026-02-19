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
    ui->keyEdit->setPlaceholderText("РџРѕР»Рµ РґР»СЏ РєР»СЋС‡Р° РїСЂРѕРґСѓРєС‚Р°");

    ui->hwidEdit->setToolTip("ID РјР°С€РёРЅС‹");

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
        QMessageBox::warning(this, "РђРєС‚РёРІР°С†РёСЏ РїСЂРѕРґСѓРєС‚Р°", "РќРµРєРѕСЂСЂРµРєС‚РЅС‹Р№ РєР»СЋС‡ РїСЂРѕРґСѓРєС‚Р°.\nРџРѕР¶Р°Р»СѓР№СЃС‚Р°, СЃРІСЏР¶РёС‚РµСЃСЊ СЃ РЅР°РјРё РїРѕ СЌР»РµРєС‚СЂРѕРЅРЅРѕР№ РїРѕС‡С‚Рµ pio@ite.spb.ru, РґР»СЏ Р°РЅР°Р»РёР·Р° РїСЂРѕР±Р»РµРјС‹.",
                                       QMessageBox::Ok);
    }
    else
    {
        emit registered();
        close();
    }
}
} // namespace app::ui





