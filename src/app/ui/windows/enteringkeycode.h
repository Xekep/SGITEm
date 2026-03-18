#ifndef ENTERINGKEYCODE_H
#define ENTERINGKEYCODE_H

#include <QDialog>
#include <QMessageBox>
#include <QString>

#include "app/core/activate.h"

namespace Ui {
class EnteringKeyCode;
}

namespace app::ui
{
class EnteringKeyCode : public QDialog
{
    Q_OBJECT

public:
    explicit EnteringKeyCode(app::core::Activate& activate, QWidget *parent = 0);
    ~EnteringKeyCode();

private:
    Ui::EnteringKeyCode *ui;
    app::core::Activate& activate_;
    QString lastAutoAppliedKey_;
    bool clipboardAutoApplyInProgress_ = false;

    bool tryApplyKey(const QString& keyText, bool showErrors);
    void tryApplyClipboardKey();

signals:
    void registered();

public slots:
    void registerButton();
    void clipboardChanged();
};
} // namespace app::ui

#endif // ENTERINGKEYCODE_H

