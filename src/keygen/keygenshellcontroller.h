#ifndef KEYGENSHELLCONTROLLER_H
#define KEYGENSHELLCONTROLLER_H

#include <functional>

#include <QString>

#include "database.h"

class QAction;
class QMenuBar;
class QLineEdit;
class QStatusBar;
class QWidget;

namespace app::keygen
{
class KeyListController;
class OrganisationListController;
class KeyGenConfig;

class KeyGenShellController
{
public:
    enum class Notice
    {
        OrganisationActionDone,
        KeyActionDone,
        NetworkNoResponse,
        KeyReady,
        KeyCopied,
        SettingsSaved,
        NoExportData,
        CsvExported
    };

    struct MenuArgs
    {
        QWidget* parent = nullptr;
        QMenuBar* menuBar = nullptr;
        std::function<void()> openSettings;
        std::function<void()> manageTokens;
        std::function<void()> refreshOrganisations;
        std::function<void()> exportVisibleKeys;
    };

    struct MenuHandles
    {
        QAction* manageTokensAction = nullptr;
        QAction* refreshOrganisationsAction = nullptr;
        QAction* exportVisibleKeysAction = nullptr;
    };

    struct OpenSettingsArgs
    {
        QWidget* parent = nullptr;
        KeyGenConfig* config = nullptr;
        QStatusBar* statusBar = nullptr;
        std::function<void(bool reloadData)> applyConfig;
    };

    struct ApplyConfigArgs
    {
        const KeyGenConfig* config = nullptr;
        Database* db = nullptr;
        QStatusBar* statusBar = nullptr;
        bool localGenerationMode = false;
        bool reloadData = false;
        std::function<void()> clearOrganisationState;
        std::function<void()> reloadOrganisations;
        std::function<void()> generateKey;
        std::function<void()> updateActionAvailability;
    };

    struct ClearOrganisationStateArgs
    {
        OrganisationListController* organisationListController = nullptr;
        KeyListController* keyListController = nullptr;
        std::function<void()> updateActionAvailability;
    };

    struct ClearKeyTableArgs
    {
        KeyListController* keyListController = nullptr;
        std::function<void()> updateActionAvailability;
    };

    struct ExportArgs
    {
        QWidget* parent = nullptr;
        QStatusBar* statusBar = nullptr;
        KeyListController* keyListController = nullptr;
        const std::vector<KeyInfo>* keys = nullptr;
        QLineEdit* organisationNameEdit = nullptr;
    };

    MenuHandles setupMenu(const MenuArgs& args) const;
    bool openSettingsDialog(const OpenSettingsArgs& args) const;
    void applyConfig(const ApplyConfigArgs& args) const;
    void clearOrganisationState(const ClearOrganisationStateArgs& args) const;
    void clearKeyTable(const ClearKeyTableArgs& args) const;
    bool exportVisibleKeysToCsv(const ExportArgs& args) const;
    bool validateApiReady(const QString& actionName, const KeyGenConfig& config, QStatusBar* statusBar) const;
    bool validateGenerationReady(const KeyGenConfig& config, QStatusBar* statusBar) const;
    void showNotice(QStatusBar* statusBar, Notice notice) const;
    void showError(QStatusBar* statusBar, const QString& reason) const;

private:
    static QString safeFileStem(QString value);
    static QString noticeText(Notice notice);
    static int noticeTimeoutMs(Notice notice);
};
} // namespace app::keygen

#endif // KEYGENSHELLCONTROLLER_H
