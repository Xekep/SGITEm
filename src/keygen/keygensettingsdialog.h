#ifndef KEYGENSETTINGSDIALOG_H
#define KEYGENSETTINGSDIALOG_H

#include <QCheckBox>
#include <QDialog>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QStackedWidget>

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
    void updateModeUi();
    KeyGenConfig currentConfig() const;

    QRadioButton* apiModeRadioButton_ = nullptr;
    QRadioButton* localModeRadioButton_ = nullptr;
    QLabel* modeDescriptionLabel_ = nullptr;
    QStackedWidget* modeStack_ = nullptr;

    QLineEdit* hostEdit_ = nullptr;
    QSpinBox* portSpin_ = nullptr;
    QCheckBox* httpsCheck_ = nullptr;
    QLineEdit* tokenEdit_ = nullptr;
    QPushButton* testConnectionButton_ = nullptr;

    QGroupBox* verifyGroup_ = nullptr;
    QPlainTextEdit* publicKeyEdit_ = nullptr;
    QPlainTextEdit* privateKeyEdit_ = nullptr;
    QLabel* localModeWarningLabel_ = nullptr;

    QPushButton* importButton_ = nullptr;
    QPushButton* exportButton_ = nullptr;
    QPushButton* guideButton_ = nullptr;
    QLabel* statusLabel_ = nullptr;
};
} // namespace app::keygen

#endif // KEYGENSETTINGSDIALOG_H
