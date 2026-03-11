#ifndef KEYGENSETTINGSDIALOG_H
#define KEYGENSETTINGSDIALOG_H

#include <QCheckBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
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
    void setStatus(const QString& text, bool success);
    KeyGenConfig currentConfig() const;

    QLineEdit* hostEdit = nullptr;
    QSpinBox* portSpin = nullptr;
    QCheckBox* httpsCheck = nullptr;
    QLineEdit* tokenEdit = nullptr;
    QPlainTextEdit* publicKeyEdit = nullptr;
    QPlainTextEdit* privateKeyEdit = nullptr;
    QPushButton* testConnectionButton = nullptr;
    QPushButton* importButton = nullptr;
    QPushButton* exportButton = nullptr;
    QPushButton* guideButton = nullptr;
    QLabel* statusLabel = nullptr;
};
} // namespace app::keygen

#endif // KEYGENSETTINGSDIALOG_H
