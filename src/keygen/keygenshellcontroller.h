#ifndef KEYGENSHELLCONTROLLER_H
#define KEYGENSHELLCONTROLLER_H

#include <functional>

#include <QString>
#include <QVector>

#include "database.h"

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
        std::function<void()> refreshOrganisations;
        std::function<void()> exportVisibleKeys;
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
        std::function<void()> clearOrganisationState;
        std::function<void()> reloadOrganisations;
        std::function<void()> generateKey;
        std::function<void()> updateActionAvailability;
    };

    struct ClearOrganisationStateArgs
    {
        OrganisationListController* organisationListController = nullptr;
        KeyListController* keyListController = nullptr;
        QLineEdit* orgIdEdit = nullptr;
        QLineEdit* organisationNameEdit = nullptr;
        QLineEdit* hwidEdit = nullptr;
        QLineEdit* commentEdit = nullptr;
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

    void SetupMenu(const MenuArgs& args) const;
    bool OpenSettingsDialog(const OpenSettingsArgs& args) const;
    void ApplyConfig(const ApplyConfigArgs& args) const;
    void ClearOrganisationState(const ClearOrganisationStateArgs& args) const;
    void ClearKeyTable(const ClearKeyTableArgs& args) const;
    bool ExportVisibleKeysToCsv(const ExportArgs& args) const;
    bool ValidateApiReady(const QString& actionName, const KeyGenConfig& config, QStatusBar* statusBar) const;
    bool ValidateGenerationReady(const KeyGenConfig& config, QStatusBar* statusBar) const;
    void ShowNotice(QStatusBar* statusBar, Notice notice) const;
    void ShowError(QStatusBar* statusBar, const QString& reason) const;

private:
    static QString SafeFileStem(QString value);
    static QString NoticeText(Notice notice);
    static int NoticeTimeoutMs(Notice notice);
};
} // namespace app::keygen

#endif // KEYGENSHELLCONTROLLER_H
