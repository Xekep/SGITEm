#ifndef KEYGENSETTINGSDIALOG_H
#define KEYGENSETTINGSDIALOG_H

#include <QCheckBox>
#include <QDialog>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QSpinBox>

#include "keygenconfig.h"

namespace app::keygen
{
class KeyGenSettingsDialog : public QDialog
{
public:
    explicit KeyGenSettingsDialog(const KeyGenConfig& config, QWidget* parent = nullptr);
    KeyGenConfig config() const;

private:
    QLineEdit* hostEdit = nullptr;
    QSpinBox* portSpin = nullptr;
    QCheckBox* httpsCheck = nullptr;
    QLineEdit* tokenEdit = nullptr;
    QPlainTextEdit* publicKeyEdit = nullptr;
    QPlainTextEdit* privateKeyEdit = nullptr;
};
} // namespace app::keygen

#endif // KEYGENSETTINGSDIALOG_H
