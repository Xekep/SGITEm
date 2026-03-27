#ifndef TOKENMANAGEMENTDIALOG_H
#define TOKENMANAGEMENTDIALOG_H

#include <vector>

#include <QDialog>

#include "tokenadminclient.h"

class QCheckBox;
class QDialogButtonBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace app::keygen
{
class TokenManagementDialog : public QDialog
{
public:
    explicit TokenManagementDialog(const RequesterSettings& settings, QWidget* parent = nullptr);

private:
    void loadTokens();
    void populateTable(const TokenListResult& result);
    void updateSelectionState();
    void createToken();
    void toggleSelectedToken();
    QStringList selectedScopes() const;
    int selectedTokenIndex() const;
    void setStatus(const QString& text, bool success);

    TokenAdminClient client_;
    std::vector<ApiTokenInfo> tokens_;
    int currentActorId_ = 0;

    QTableWidget* tokensTable_ = nullptr;
    QPushButton* refreshButton_ = nullptr;
    QPushButton* toggleActiveButton_ = nullptr;
    QLineEdit* labelEdit_ = nullptr;
    QLineEdit* commentEdit_ = nullptr;
    QCheckBox* readScopeCheck_ = nullptr;
    QCheckBox* issueScopeCheck_ = nullptr;
    QCheckBox* deleteScopeCheck_ = nullptr;
    QCheckBox* adminScopeCheck_ = nullptr;
    QPushButton* createTokenButton_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QDialogButtonBox* buttonBox_ = nullptr;
};
} // namespace app::keygen

#endif // TOKENMANAGEMENTDIALOG_H
