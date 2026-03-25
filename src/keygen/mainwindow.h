#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QLineEdit>


#include "database.h"
#include "keygenconfig.h"
#include "keygenerationformcontroller.h"
#include "keygenshellcontroller.h"
#include "organisationlistcontroller.h"
#include "keylistcontroller.h"

namespace Ui {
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
    void changeTable();
    void on_comboBox_currentIndexChanged(int index);
    void on_checkKeyButton_clicked();
    void on_copyKeyButton_clicked();
    void GenerateKey();
    void DBReadOrganisations();
    void DBReadKeys();
    void DBAddKey();

    void TableOrganisationsIni();
    void TableKeysIni();
    void TableOptionsIni();
    void setupMenu();
    void setupFilters();
    void openSettings();
    void applyConfig(bool reloadData);
    void clearOrganisationState();
    void clearKeyTable();
    void exportVisibleKeysToCsv();
    void fillFormFromKeyRow(int sourceRow);
    void updateActionAvailability();
    bool validateApiReady(const QString& actionName) const;
    bool validateGenerationReady() const;
    int selectedOrganisationRow() const;

    Ui::MainWindow* ui = nullptr;
    QLineEdit* organisationFilterEdit = nullptr;
    QLineEdit* keyFilterEdit = nullptr;
    KeyGenerationFormController keyGenerationFormController_;
    KeyGenShellController keyGenShellController_;
    OrganisationListController organisationListController_;
    KeyListController keyListController_;
    KeyGenConfig config;
    Database db;
};
} // namespace app::keygen

#endif // MAINWINDOW_H
