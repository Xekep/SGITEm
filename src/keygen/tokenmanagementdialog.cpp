#include "tokenmanagementdialog.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QColor>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include "app/core/utf8text.h"

namespace app::keygen
{
namespace
{
QString displayDate(const QString& value)
{
    return value.isEmpty() ? app::core::utf8::u8s(u8"—") : value;
}

QString displayText(const QString& value)
{
    return value.trimmed().isEmpty() ? app::core::utf8::u8s(u8"—") : value.trimmed();
}

QString createdTokenMessage(const CreatedTokenInfo& token)
{
    return app::core::utf8::u8s(
               u8"Новый токен создан и скопирован в буфер обмена.\n\n"
               u8"Метка: %1\n"
               u8"Права: %2\n\n"
               u8"Сохрани токен сейчас. Повторно его значение не показывается.\n\n"
               u8"%3")
        .arg(token.label, token.scopes, token.plainToken);
}
} // namespace

TokenManagementDialog::TokenManagementDialog(const RequesterSettings& settings, QWidget* parent)
    : QDialog(parent)
    , client_(settings, this)
{
    setWindowTitle(app::core::utf8::u8s(u8"Токены API"));
    resize(920, 620);

    auto* mainLayout = new QVBoxLayout(this);

    auto* tableGroup = new QGroupBox(app::core::utf8::u8s(u8"Выданные токены"), this);
    auto* tableLayout = new QVBoxLayout(tableGroup);
    tokensTable_ = new QTableWidget(tableGroup);
    tokensTable_->setColumnCount(7);
    tokensTable_->setHorizontalHeaderLabels(QStringList()
                                            << app::core::utf8::u8s(u8"Метка")
                                            << app::core::utf8::u8s(u8"Права")
                                            << app::core::utf8::u8s(u8"Статус")
                                            << app::core::utf8::u8s(u8"Создан")
                                            << app::core::utf8::u8s(u8"Последнее использование")
                                            << app::core::utf8::u8s(u8"Кем создан")
                                            << app::core::utf8::u8s(u8"Комментарий"));
    tokensTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tokensTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tokensTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    tokensTable_->horizontalHeader()->setStretchLastSection(true);
    tokensTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    tokensTable_->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Stretch);
    tokensTable_->verticalHeader()->setVisible(false);

    auto* tableButtonsLayout = new QHBoxLayout();
    refreshButton_ = new QPushButton(app::core::utf8::u8s(u8"Обновить"), tableGroup);
    toggleActiveButton_ = new QPushButton(app::core::utf8::u8s(u8"Отключить"), tableGroup);
    tableButtonsLayout->addWidget(refreshButton_);
    tableButtonsLayout->addWidget(toggleActiveButton_);
    tableButtonsLayout->addStretch(1);

    tableLayout->addWidget(tokensTable_);
    tableLayout->addLayout(tableButtonsLayout);

    auto* createGroup = new QGroupBox(app::core::utf8::u8s(u8"Выпуск нового токена"), this);
    auto* createLayout = new QFormLayout(createGroup);
    labelEdit_ = new QLineEdit(createGroup);
    commentEdit_ = new QLineEdit(createGroup);

    auto* scopesLayout = new QHBoxLayout();
    readScopeCheck_ = new QCheckBox(QStringLiteral("read"), createGroup);
    issueScopeCheck_ = new QCheckBox(QStringLiteral("issue"), createGroup);
    deleteScopeCheck_ = new QCheckBox(QStringLiteral("delete"), createGroup);
    adminScopeCheck_ = new QCheckBox(QStringLiteral("admin"), createGroup);
    readScopeCheck_->setChecked(true);
    issueScopeCheck_->setChecked(true);
    deleteScopeCheck_->setChecked(true);
    scopesLayout->addWidget(readScopeCheck_);
    scopesLayout->addWidget(issueScopeCheck_);
    scopesLayout->addWidget(deleteScopeCheck_);
    scopesLayout->addWidget(adminScopeCheck_);
    scopesLayout->addStretch(1);

    createTokenButton_ = new QPushButton(app::core::utf8::u8s(u8"Выпустить токен"), createGroup);

    createLayout->addRow(app::core::utf8::u8s(u8"Метка"), labelEdit_);
    createLayout->addRow(app::core::utf8::u8s(u8"Комментарий"), commentEdit_);
    createLayout->addRow(app::core::utf8::u8s(u8"Права"), scopesLayout);
    createLayout->addRow(QString(), createTokenButton_);

    statusLabel_ = new QLabel(this);
    statusLabel_->setWordWrap(true);

    buttonBox_ = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttonBox_, &QDialogButtonBox::rejected, this, &QDialog::reject);

    mainLayout->addWidget(tableGroup);
    mainLayout->addWidget(createGroup);
    mainLayout->addWidget(statusLabel_);
    mainLayout->addWidget(buttonBox_);

    connect(refreshButton_, &QPushButton::clicked, this, &TokenManagementDialog::loadTokens);
    connect(toggleActiveButton_, &QPushButton::clicked, this, &TokenManagementDialog::toggleSelectedToken);
    connect(createTokenButton_, &QPushButton::clicked, this, &TokenManagementDialog::createToken);
    connect(tokensTable_, &QTableWidget::itemSelectionChanged, this, &TokenManagementDialog::updateSelectionState);

    updateSelectionState();
    loadTokens();
}

void TokenManagementDialog::loadTokens()
{
    refreshButton_->setEnabled(false);
    toggleActiveButton_->setEnabled(false);
    setStatus(app::core::utf8::u8s(u8"Загрузка списка токенов..."), true);

    client_.readTokens(
        [this](const TokenListResult& result) {
            populateTable(result);
            refreshButton_->setEnabled(true);
            setStatus(app::core::utf8::u8s(u8"Список токенов обновлён"), true);
        },
        [this](const QString& error) {
            refreshButton_->setEnabled(true);
            setStatus(error, false);
        });
}

void TokenManagementDialog::populateTable(const TokenListResult& result)
{
    tokens_ = result.tokens;
    currentActorId_ = result.currentActorId;

    tokensTable_->setRowCount(static_cast<int>(tokens_.size()));
    for (int row = 0; row < static_cast<int>(tokens_.size()); ++row)
    {
        const ApiTokenInfo& token = tokens_[row];

        const QString status = token.active
            ? app::core::utf8::u8s(u8"Активен")
            : app::core::utf8::u8s(u8"Отключён");
        const QString createdBy = token.createdBy.isEmpty()
            ? (token.id == currentActorId_
                   ? app::core::utf8::u8s(u8"Текущий токен")
                   : app::core::utf8::u8s(u8"—"))
            : token.createdBy;

        const QStringList columns = {
            token.label,
            token.scopes,
            status,
            displayDate(token.createdAt),
            displayDate(token.lastUsedAt),
            createdBy,
            displayText(token.comment),
        };

        for (int column = 0; column < columns.size(); ++column)
        {
            auto* item = new QTableWidgetItem(columns[column]);
            item->setData(Qt::UserRole, token.id);
            item->setData(Qt::UserRole + 1, token.active);
            item->setTextAlignment(column == 6 ? Qt::AlignLeft | Qt::AlignVCenter : Qt::AlignCenter);
            if (!token.active)
                item->setForeground(QBrush(QColor(145, 32, 24)));
            tokensTable_->setItem(row, column, item);
        }
    }

    tokensTable_->resizeRowsToContents();
    updateSelectionState();
}

void TokenManagementDialog::updateSelectionState()
{
    const int index = selectedTokenIndex();
    if (index < 0 || index >= static_cast<int>(tokens_.size()))
    {
        toggleActiveButton_->setEnabled(false);
        toggleActiveButton_->setText(app::core::utf8::u8s(u8"Отключить"));
        return;
    }

    const ApiTokenInfo& token = tokens_[index];
    if (token.id == currentActorId_)
    {
        toggleActiveButton_->setEnabled(false);
        toggleActiveButton_->setText(app::core::utf8::u8s(u8"Нельзя отключить текущий токен"));
        return;
    }

    toggleActiveButton_->setEnabled(true);
    toggleActiveButton_->setText(token.active
                                     ? app::core::utf8::u8s(u8"Отключить")
                                     : app::core::utf8::u8s(u8"Включить"));
}

void TokenManagementDialog::createToken()
{
    const QString label = labelEdit_->text().trimmed();
    const QString comment = commentEdit_->text().trimmed();
    const QStringList scopes = selectedScopes();

    if (label.isEmpty())
    {
        setStatus(app::core::utf8::u8s(u8"Метка токена не может быть пустой"), false);
        return;
    }
    if (scopes.isEmpty())
    {
        setStatus(app::core::utf8::u8s(u8"Выбери хотя бы одно право для нового токена"), false);
        return;
    }

    createTokenButton_->setEnabled(false);
    setStatus(app::core::utf8::u8s(u8"Выпуск токена..."), true);

    client_.createToken(
        label,
        scopes,
        comment,
        [this](const CreatedTokenInfo& token) {
            createTokenButton_->setEnabled(true);
            labelEdit_->clear();
            commentEdit_->clear();
            QApplication::clipboard()->setText(token.plainToken);
            QMessageBox::information(
                this,
                app::core::utf8::u8s(u8"Токен создан"),
                createdTokenMessage(token),
                QMessageBox::Ok);
            setStatus(app::core::utf8::u8s(u8"Новый токен выпущен"), true);
            loadTokens();
        },
        [this](const QString& error) {
            createTokenButton_->setEnabled(true);
            setStatus(error, false);
        });
}

void TokenManagementDialog::toggleSelectedToken()
{
    const int index = selectedTokenIndex();
    if (index < 0 || index >= static_cast<int>(tokens_.size()))
        return;

    const ApiTokenInfo& token = tokens_[index];
    if (token.id == currentActorId_)
    {
        setStatus(app::core::utf8::u8s(u8"Нельзя отключить текущий admin-токен"), false);
        return;
    }

    const bool newActiveState = !token.active;
    toggleActiveButton_->setEnabled(false);
    setStatus(
        newActiveState
            ? app::core::utf8::u8s(u8"Включение токена...")
            : app::core::utf8::u8s(u8"Отключение токена..."),
        true);

    client_.setTokenActive(
        token.id,
        newActiveState,
        [this, newActiveState]() {
            setStatus(
                newActiveState
                    ? app::core::utf8::u8s(u8"Токен включён")
                    : app::core::utf8::u8s(u8"Токен отключён"),
                true);
            loadTokens();
        },
        [this](const QString& error) {
            setStatus(error, false);
            updateSelectionState();
        });
}

QStringList TokenManagementDialog::selectedScopes() const
{
    QStringList scopes;
    if (readScopeCheck_->isChecked())
        scopes.push_back(QStringLiteral("read"));
    if (issueScopeCheck_->isChecked())
        scopes.push_back(QStringLiteral("issue"));
    if (deleteScopeCheck_->isChecked())
        scopes.push_back(QStringLiteral("delete"));
    if (adminScopeCheck_->isChecked())
        scopes.push_back(QStringLiteral("admin"));
    return scopes;
}

int TokenManagementDialog::selectedTokenIndex() const
{
    const QModelIndexList rows = tokensTable_->selectionModel() == nullptr
        ? QModelIndexList()
        : tokensTable_->selectionModel()->selectedRows();
    if (rows.isEmpty())
        return -1;
    return rows.constFirst().row();
}

void TokenManagementDialog::setStatus(const QString& text, bool success)
{
    statusLabel_->setText(text);
    statusLabel_->setStyleSheet(
        QStringLiteral("color: %1;").arg(success ? QStringLiteral("#166534") : QStringLiteral("#b42318")));
}
} // namespace app::keygen
