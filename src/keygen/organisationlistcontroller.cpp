#include "organisationlistcontroller.h"

#include <QAction>
#include <QHeaderView>
#include <QItemSelection>
#include <QLineEdit>
#include <QMenu>
#include <QPalette>
#include <QRegularExpression>
#include <QSortFilterProxyModel>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QTableView>

#include "database.h"

namespace app::keygen
{
void OrganisationListController::setup(QTableView* tableView, QLineEdit* filterEdit, QWidget* menuParent)
{
    tableView_ = tableView;
    menuParent_ = menuParent != nullptr ? menuParent : tableView;

    model_ = new QStandardItemModel(tableView_);
    model_->setColumnCount(2);
    model_->setHorizontalHeaderLabels(
        QStringList() << QStringLiteral("ID") << QStringLiteral("Название организации"));

    proxyModel_ = new QSortFilterProxyModel(tableView_);
    proxyModel_->setSourceModel(model_);
    proxyModel_->setFilterCaseSensitivity(Qt::CaseInsensitive);
    proxyModel_->setFilterKeyColumn(-1);

    tableView_->setModel(proxyModel_);
    tableView_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableView_->setSelectionMode(QAbstractItemView::SingleSelection);
    tableView_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    tableView_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);

    QPalette palette = tableView_->palette();
    palette.setColor(QPalette::Inactive, QPalette::Highlight, palette.color(QPalette::Active, QPalette::Highlight));
    palette.setColor(QPalette::Inactive, QPalette::HighlightedText, Qt::white);
    tableView_->setPalette(palette);

    QObject::connect(filterEdit, &QLineEdit::textChanged, tableView_, [this](const QString& text) {
        if (proxyModel_ == nullptr)
            return;
        proxyModel_->setFilterRegularExpression(
            QRegularExpression(QRegularExpression::escape(text), QRegularExpression::CaseInsensitiveOption));
    });

    QObject::connect(tableView_->selectionModel(),
                     &QItemSelectionModel::selectionChanged,
                     tableView_,
                     [this](const QItemSelection& selected, const QItemSelection&) {
                         if (selected.isEmpty() || onSelectionChanged == nullptr)
                             return;
                         const int sourceRow = mapToSourceRow(selected.indexes().constFirst());
                         if (sourceRow >= 0)
                             onSelectionChanged(sourceRow);
                     });

    tableView_->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(tableView_, &QTableView::customContextMenuRequested, tableView_, [this](const QPoint& pos) {
        showContextMenu(pos);
    });
}

void OrganisationListController::populate(const std::vector<OrganisationInfo>& organisations)
{
    if (model_ == nullptr)
        return;

    model_->removeRows(0, model_->rowCount());

    for (const auto& organisation : organisations)
    {
        QList<QStandardItem*> items;

        auto* idItem = new QStandardItem(QString::number(organisation.ID));
        idItem->setFlags(idItem->flags() & ~Qt::ItemIsEditable);
        idItem->setTextAlignment(Qt::AlignCenter);
        items.append(idItem);

        auto* nameItem = new QStandardItem(organisation.Name);
        nameItem->setFlags(nameItem->flags() & ~Qt::ItemIsEditable);
        nameItem->setTextAlignment(Qt::AlignCenter);
        items.append(nameItem);

        model_->appendRow(items);
    }
}

void OrganisationListController::clear()
{
    if (model_ != nullptr)
        model_->removeRows(0, model_->rowCount());
}

void OrganisationListController::clearSelection()
{
    if (tableView_ != nullptr && tableView_->selectionModel() != nullptr)
        tableView_->selectionModel()->clear();
}

int OrganisationListController::currentSourceRow() const
{
    if (tableView_ == nullptr || tableView_->selectionModel() == nullptr)
        return -1;

    const QModelIndex currentIndex = tableView_->selectionModel()->currentIndex();
    if (!currentIndex.isValid())
        return -1;

    return mapToSourceRow(currentIndex);
}

int OrganisationListController::mapToSourceRow(const QModelIndex& index) const
{
    if (!index.isValid() || proxyModel_ == nullptr)
        return -1;
    return proxyModel_->mapToSource(index).row();
}

void OrganisationListController::showContextMenu(const QPoint& pos)
{
    if (tableView_ == nullptr)
        return;

    const QModelIndex clickedIndex = tableView_->indexAt(pos);
    if (clickedIndex.isValid())
        tableView_->selectRow(clickedIndex.row());

    QMenu menu(menuParent_);

    QAction* addAction = menu.addAction(QStringLiteral("Добавить"));
    QObject::connect(addAction, &QAction::triggered, tableView_, [this]() {
        if (onAddRequested != nullptr)
            onAddRequested();
    });

    QAction* refreshAction = menu.addAction(QStringLiteral("Обновить список"));
    QObject::connect(refreshAction, &QAction::triggered, tableView_, [this]() {
        if (onRefreshRequested != nullptr)
            onRefreshRequested();
    });

    if (clickedIndex.isValid())
    {
        const int sourceRow = mapToSourceRow(clickedIndex);
        QAction* deleteAction = menu.addAction(QStringLiteral("Удалить"));
        QObject::connect(deleteAction, &QAction::triggered, tableView_, [this, sourceRow]() {
            if (sourceRow >= 0 && onDeleteRequested != nullptr)
                onDeleteRequested(sourceRow);
        });
    }

    menu.exec(tableView_->viewport()->mapToGlobal(pos));
}
} // namespace app::keygen
