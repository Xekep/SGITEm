#include "keylistcontroller.h"

#include <QAction>
#include <QBrush>
#include <QColor>
#include <QDateTime>
#include <QHeaderView>
#include <QLineEdit>
#include <QMenu>
#include <QPalette>
#include <QRegularExpression>
#include <QSortFilterProxyModel>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QTableView>

#include "database.h"
#include "keycsvexporter.h"

namespace app::keygen
{
void KeyListController::setup(QTableView* tableView, QLineEdit* filterEdit, QWidget* menuParent)
{
    tableView_ = tableView;
    menuParent_ = menuParent != nullptr ? menuParent : tableView;

    model_ = new QStandardItemModel(tableView_);
    model_->setColumnCount(5);
    model_->setHorizontalHeaderLabels(QStringList()
                                      << QStringLiteral("HWID")
                                      << QStringLiteral("Статус")
                                      << QStringLiteral("Истекает")
                                      << QStringLiteral("Сгенерирован")
                                      << QStringLiteral("Комментарий"));

    proxyModel_ = new QSortFilterProxyModel(tableView_);
    proxyModel_->setSourceModel(model_);
    proxyModel_->setFilterCaseSensitivity(Qt::CaseInsensitive);
    proxyModel_->setFilterKeyColumn(-1);

    tableView_->setModel(proxyModel_);
    tableView_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    tableView_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tableView_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    tableView_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tableView_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableView_->setSelectionMode(QAbstractItemView::SingleSelection);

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

    QObject::connect(tableView_, &QTableView::clicked, tableView_, [this](const QModelIndex& index) {
        const int sourceRow = mapToSourceRow(index);
        if (sourceRow >= 0 && onRowActivated != nullptr)
            onRowActivated(sourceRow);
    });

    tableView_->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(tableView_, &QTableView::customContextMenuRequested, tableView_, [this](const QPoint& pos) {
        showContextMenu(pos);
    });
}

void KeyListController::populate(const std::vector<KeyInfo>& keys)
{
    keys_ = &keys;
    if (model_ == nullptr)
        return;

    model_->removeRows(0, model_->rowCount());

    for (const auto& keyInfo : keys)
    {
        const QString statusText = keyInfo.StatusText.isEmpty()
            ? (keyInfo.Revoked ? QStringLiteral("Отозван") : QStringLiteral("Активен"))
            : keyInfo.StatusText;
        const QString createDate = QDateTime::fromString(
                                       keyInfo.CreateDate,
                                       QStringLiteral("yyyy-MM-dd hh:mm:ss"))
                                       .toString(QStringLiteral("yyyy-MM-dd HH:mm"));

        QList<QStandardItem*> items;
        items << new QStandardItem(keyInfo.HWID)
              << new QStandardItem(statusText)
              << new QStandardItem(keyInfo.Expire ? keyInfo.ExpireDate : QStringLiteral("Никогда"))
              << new QStandardItem(createDate)
              << new QStandardItem(keyInfo.Comment);

        const QString tooltip = QStringLiteral(
                                    "Опции: %1\nСоздал: %2\nИсточник перевыпуска: %3\nПричина отзыва: %4")
                                    .arg(KeyCsvExporter::BuildOptionsSummary(keyInfo),
                                         keyInfo.CreatedBy.isEmpty() ? QStringLiteral("n/a") : keyInfo.CreatedBy,
                                         keyInfo.ReissueSourceKeyID > 0 ? QString::number(keyInfo.ReissueSourceKeyID)
                                                                        : QStringLiteral("нет"),
                                         keyInfo.RevokedReason.isEmpty() ? QStringLiteral("нет") : keyInfo.RevokedReason);

        for (auto* item : items)
        {
            item->setFlags(item->flags() & ~Qt::ItemIsEditable);
            item->setTextAlignment(Qt::AlignCenter);
            item->setToolTip(tooltip);
            if (keyInfo.Revoked)
            {
                item->setBackground(QBrush(QColor(255, 238, 238)));
                item->setForeground(QBrush(QColor(145, 32, 24)));
            }
        }

        model_->appendRow(items);
    }
}

void KeyListController::clear()
{
    keys_ = nullptr;
    if (model_ != nullptr)
        model_->removeRows(0, model_->rowCount());
}

QVector<int> KeyListController::visibleSourceRows() const
{
    QVector<int> rows;
    if (proxyModel_ == nullptr)
        return rows;

    for (int row = 0; row < proxyModel_->rowCount(); ++row)
    {
        const int sourceRow = mapToSourceRow(proxyModel_->index(row, 0));
        if (sourceRow >= 0)
            rows.push_back(sourceRow);
    }
    return rows;
}

int KeyListController::mapToSourceRow(const QModelIndex& index) const
{
    if (!index.isValid() || proxyModel_ == nullptr)
        return -1;
    return proxyModel_->mapToSource(index).row();
}

void KeyListController::showContextMenu(const QPoint& pos)
{
    if (tableView_ == nullptr)
        return;

    const QModelIndex clickedIndex = tableView_->indexAt(pos);
    if (clickedIndex.isValid())
        tableView_->selectRow(clickedIndex.row());

    const int sourceRow = mapToSourceRow(clickedIndex);

    QMenu menu(menuParent_);

    QAction* refreshAction = menu.addAction(QStringLiteral("Обновить список"));
    QObject::connect(refreshAction, &QAction::triggered, tableView_, [this]() {
        if (onRefreshRequested != nullptr)
            onRefreshRequested();
    });

    QAction* exportAction = menu.addAction(QStringLiteral("Экспорт в CSV"));
    QObject::connect(exportAction, &QAction::triggered, tableView_, [this]() {
        if (onExportRequested != nullptr)
            onExportRequested();
    });

    if (keys_ != nullptr && sourceRow >= 0 && sourceRow < static_cast<int>(keys_->size()))
    {
        QAction* reissueAction = menu.addAction(QStringLiteral("Перевыпустить"));
        QObject::connect(reissueAction, &QAction::triggered, tableView_, [this, sourceRow]() {
            if (onReissueRequested != nullptr)
                onReissueRequested(sourceRow);
        });

        if (keys_->at(sourceRow).Revoked)
        {
            QAction* restoreAction = menu.addAction(QStringLiteral("Снять отзыв"));
            QObject::connect(restoreAction, &QAction::triggered, tableView_, [this, sourceRow]() {
                if (onRestoreRequested != nullptr)
                    onRestoreRequested(sourceRow);
            });
        }
        else
        {
            QAction* revokeAction = menu.addAction(QStringLiteral("Отозвать"));
            QObject::connect(revokeAction, &QAction::triggered, tableView_, [this, sourceRow]() {
                if (onRevokeRequested != nullptr)
                    onRevokeRequested(sourceRow);
            });
        }

        QAction* deleteAction = menu.addAction(QStringLiteral("Удалить запись"));
        QObject::connect(deleteAction, &QAction::triggered, tableView_, [this, sourceRow]() {
            if (onDeleteRequested != nullptr)
                onDeleteRequested(sourceRow);
        });
    }

    menu.exec(tableView_->viewport()->mapToGlobal(pos));
}
} // namespace app::keygen
