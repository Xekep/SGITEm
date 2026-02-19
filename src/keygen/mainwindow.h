#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QtGui>
#include <QtCore>

#include <QMainWindow>
#include <QMessageBox>
#include <QTableView>
#include <QJsonArray>
#include <QMessageBox>
#include <QList>
#include <QStandardItem>
#include <QInputDialog>
#include <QMenu>
#include <QDateTime>
#include <vector>
#include "keygen.h"
#include "database.h"

namespace Ui {
class MainWindow;
}

namespace app::keygen
{
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = 0);
    ~MainWindow();

private slots:
    void changeTable();

    void on_comboBox_currentIndexChanged(int index);

    void on_checkKeyButton_clicked();

    void on_copyKeyButton_clicked();

    void GenerateKey();

private:
    Ui::MainWindow *ui;
    keygen key;
    Database db = Database("lolkek");

    void TableOrganisationsIni();
    void TableKeysIni();
    void TableOptionsIni();

public slots:
    void DBReadOrganisations();
    void DBReadKeys();
    void DBAddKey();

};
} // namespace app::keygen

#endif // MAINWINDOW_H

