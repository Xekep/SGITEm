#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QAction>
#include <QLineEdit>
#include <QMainWindow>

#include "database.h"
#include "keygenconfig.h"
#include "keygenerationformcontroller.h"
#include "keylistcontroller.h"
#include "keygenshellcontroller.h"
#include "organisationlistcontroller.h"

namespace Ui
{
class MainWindow;
}

namespace app::keygen
{
class MainWindow : public QMainWindow
{
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private:
    void setupForm();
    void setupConnections();
    void setupDatabaseCallbacks();
    void handleOptionsChanged();
    void onProfileChanged(int index);
    void onCheckClipboardKeyClicked();
    void onCopyKeyClicked();
    void generateKey();
    void handleOrganisationsRead();
    void handleKeysRead();
    void addCurrentKeyToDatabase();

    void initOrganisationTable();
    void initKeyTable();
    void setupMenu();
    void setupFilters();
    void openSettings();
    void openTokenManagement();
    void applyConfig(bool reloadData);
    void refreshAdminCapability();
    void updateManageTokensVisibility();
    void clearOrganisationState();
    void clearKeyTable();
    void exportVisibleKeysToCsv();
    void fillFormFromKeyRow(int sourceRow);
    void updateActionAvailability();
    bool validateApiReady(const QString& actionName) const;
    bool validateGenerationReady() const;
    int selectedOrganisationRow() const;

    Ui::MainWindow* ui_ = nullptr;
    QLineEdit* organisationFilterEdit_ = nullptr;
    QLineEdit* keyFilterEdit_ = nullptr;
    QAction* manageTokensAction_ = nullptr;
    KeyGenerationFormController keyGenerationFormController_;
    KeyGenShellController keyGenShellController_;
    OrganisationListController organisationListController_;
    KeyListController keyListController_;
    KeyGenConfig config_;
    Database database_;
    int adminCapabilityRequestId_ = 0;
    bool apiAdminAvailable_ = false;
};
} // namespace app::keygen

#endif // MAINWINDOW_H
