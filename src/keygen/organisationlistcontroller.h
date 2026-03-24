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

    void Setup(QTableView* tableView, QLineEdit* filterEdit, QWidget* menuParent = nullptr);
    void Populate(const std::vector<OrganisationInfo>& organisations);
    void Clear();
    void ClearSelection();
    int CurrentSourceRow() const;

    SelectionCallback onSelectionChanged;
    VoidCallback onAddRequested;
    VoidCallback onRefreshRequested;
    RowCallback onDeleteRequested;

private:
    int MapToSourceRow(const QModelIndex& index) const;
    void ShowContextMenu(const QPoint& pos);

    QTableView* tableView_ = nullptr;
    QWidget* menuParent_ = nullptr;
    QStandardItemModel* model_ = nullptr;
    QSortFilterProxyModel* proxyModel_ = nullptr;
};
} // namespace app::keygen

#endif // ORGANISATIONLISTCONTROLLER_H
