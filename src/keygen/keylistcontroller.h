#ifndef KEYLISTCONTROLLER_H
#define KEYLISTCONTROLLER_H

#include <functional>
#include <vector>

#include <QModelIndex>
#include <QVector>

class QLineEdit;
class QPoint;
class QSortFilterProxyModel;
class QStandardItemModel;
class QTableView;
class QWidget;

namespace app::keygen
{
struct KeyInfo;

class KeyListController
{
public:
    using VoidCallback = std::function<void()>;
    using RowCallback = std::function<void(int sourceRow)>;

    void setup(QTableView* tableView, QLineEdit* filterEdit, QWidget* menuParent = nullptr);
    void populate(const std::vector<KeyInfo>& keys);
    void clear();
    QVector<int> visibleSourceRows() const;

    RowCallback onRowActivated;
    VoidCallback onRefreshRequested;
    VoidCallback onExportRequested;
    RowCallback onReissueRequested;
    RowCallback onRestoreRequested;
    RowCallback onRevokeRequested;
    RowCallback onDeleteRequested;

private:
    int mapToSourceRow(const QModelIndex& index) const;
    void showContextMenu(const QPoint& pos);

    QTableView* tableView_ = nullptr;
    QWidget* menuParent_ = nullptr;
    QStandardItemModel* model_ = nullptr;
    QSortFilterProxyModel* proxyModel_ = nullptr;
    const std::vector<KeyInfo>* keys_ = nullptr;
};
} // namespace app::keygen

#endif // KEYLISTCONTROLLER_H
