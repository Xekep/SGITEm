#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QLineEdit>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>

#include "database.h"
#include "keygen.h"
#include "keygenconfig.h"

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
    int mapOrganisationIndexToSourceRow(const QModelIndex& index) const;
    int mapKeyIndexToSourceRow(const QModelIndex& index) const;
    int selectedOrganisationRow() const;
    QMap<KeyGenerator::Option, bool> collectOptions() const;

    Ui::MainWindow* ui = nullptr;
    QStandardItemModel* organisationsModel = nullptr;
    QStandardItemModel* keysModel = nullptr;
    QSortFilterProxyModel* organisationsProxyModel = nullptr;
    QSortFilterProxyModel* keysProxyModel = nullptr;
    QLineEdit* organisationFilterEdit = nullptr;
    QLineEdit* keyFilterEdit = nullptr;
    KeyGenerator key;
    KeyGenConfig config;
    Database db;
};
} // namespace app::keygen

#endif // MAINWINDOW_H
