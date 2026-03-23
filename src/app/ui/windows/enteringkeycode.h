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
class ActivationKeyDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ActivationKeyDialog(app::core::Activate& activate, QWidget *parent = 0);
    ~ActivationKeyDialog();

private:
    Ui::EnteringKeyCode *ui;
    app::core::Activate& activate_;
    QString lastAutoAppliedKey_;
    bool clipboardAutoApplyInProgress_ = false;

    bool tryApplyKey(const QString& keyText, bool showErrors);
    void tryApplyClipboardKey();

signals:
    void activationStateChanged();

public slots:
    void applyEnteredKey();
    void handleClipboardChanged();
};
} // namespace app::ui

#endif // ENTERINGKEYCODE_H

