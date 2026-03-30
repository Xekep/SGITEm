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
    static constexpr int kOptionsColumnCount = 2;
    static constexpr int kOptionTextColumn = 1;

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

    void bind(const Widgets& widgets);
    void initializeFormUi() const;
    void applyProfileSelection(int index) const;
    static QString extractKeyPayload(const QString& text, QString* error = nullptr);
    GenerationResult generate(const KeyGenConfig& config) const;
    ClipboardCheckResult checkClipboardKey(const QString& clipboardText, const KeyGenConfig& config) const;
    KeyInfo buildKeyInfo() const;
    void fillFromKey(const KeyInfo& keyInfo) const;
    void copyGeneratedKeyToClipboard() const;
    void clearGeneratedKey() const;
    void setGeneratedKey(const QString& generatedKey) const;
    bool hasGeneratedKey() const;
    bool isInputReady() const;
    void setGenerateEnabled(bool enabled) const;
    void setCheckEnabled(bool enabled) const;
    void setCopyEnabled(bool enabled) const;
    void setAddToDbEnabled(bool enabled) const;

private:
    QMap<KeyGenerator::Option, bool> collectOptions() const;
    void initializeOptionsTable() const;
    void initializeProfileCombo() const;
    void initializeFieldDecorations() const;

    Widgets widgets_;
};
} // namespace app::keygen

#endif // KEYGENERATIONFORMCONTROLLER_H
