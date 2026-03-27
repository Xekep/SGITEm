#ifndef ORGANISATIONLISTCONTROLLER_H
#define ORGANISATIONLISTCONTROLLER_H

#include <functional>
#include <vector>

#include <QModelIndex>

class QLineEdit;
class QPoint;
class QSortFilterProxyModel;
class QStandardItemModel;
class QTableView;
class QWidget;

namespace app::keygen
{
struct OrganisationInfo;

class OrganisationListController
{
public:
    using SelectionCallback = std::function<void(int sourceRow)>;
    using VoidCallback = std::function<void()>;
    using RowCallback = std::function<void(int sourceRow)>;

    void setup(QTableView* tableView, QLineEdit* filterEdit, QWidget* menuParent = nullptr);
    void populate(const std::vector<OrganisationInfo>& organisations);
    void clear();
    void clearSelection();
    int currentSourceRow() const;

    SelectionCallback onSelectionChanged;
    VoidCallback onAddRequested;
    VoidCallback onRefreshRequested;
    RowCallback onDeleteRequested;

private:
    int mapToSourceRow(const QModelIndex& index) const;
    void showContextMenu(const QPoint& pos);

    QTableView* tableView_ = nullptr;
    QWidget* menuParent_ = nullptr;
    QStandardItemModel* model_ = nullptr;
    QSortFilterProxyModel* proxyModel_ = nullptr;
};
} // namespace app::keygen

#endif // ORGANISATIONLISTCONTROLLER_H
