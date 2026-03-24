#ifndef KEYGENERATIONFORMCONTROLLER_H
#define KEYGENERATIONFORMCONTROLLER_H

#include <optional>

#include <QMap>
#include <QString>

#include "database.h"
#include "keygen.h"

class QCheckBox;
class QComboBox;
class QDateEdit;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;

namespace app::keygen
{
class KeyGenConfig;

class KeyGenerationFormController
{
public:
    struct Widgets
    {
        QLineEdit* lineOrg = nullptr;
        QLineEdit* orgId = nullptr;
        QLineEdit* lineHwid = nullptr;
        QLineEdit* lineComment = nullptr;
        QPlainTextEdit* generatedKey = nullptr;
        QTableWidget* optionsTable = nullptr;
        QComboBox* profileCombo = nullptr;
        QCheckBox* expireCheckBox = nullptr;
        QDateEdit* expireDateEdit = nullptr;
        QPushButton* generateButton = nullptr;
        QPushButton* checkKeyButton = nullptr;
        QPushButton* copyKeyButton = nullptr;
        QPushButton* addKeyToDbButton = nullptr;
    };

    struct GenerationResult
    {
        bool configValid = false;
        bool inputValid = false;
        QString generatedKey;
        QString error;
    };

    struct ParsedKeyDetails
    {
        QString organisationName;
        int organisationId = 0;
        QString hwid;
        QString expireDate;
    };

    struct ClipboardCheckResult
    {
        bool success = false;
        QString error;
        std::optional<ParsedKeyDetails> details;
    };

    void Bind(const Widgets& widgets);
    void ApplyProfileSelection(int index) const;
    GenerationResult Generate(const KeyGenConfig& config) const;
    ClipboardCheckResult CheckClipboardKey(const QString& clipboardText, const KeyGenConfig& config) const;
    KeyInfo BuildKeyInfo() const;
    void FillFromKey(const KeyInfo& keyInfo) const;
    void CopyGeneratedKeyToClipboard() const;
    void ClearGeneratedKey() const;
    void SetGeneratedKey(const QString& generatedKey) const;
    bool HasGeneratedKey() const;
    bool IsInputReady() const;
    void SetGenerateEnabled(bool enabled) const;
    void SetCheckEnabled(bool enabled) const;
    void SetCopyEnabled(bool enabled) const;
    void SetAddToDbEnabled(bool enabled) const;

private:
    QMap<KeyGenerator::Option, bool> CollectOptions() const;

    Widgets widgets_;
};
} // namespace app::keygen

#endif // KEYGENERATIONFORMCONTROLLER_H
