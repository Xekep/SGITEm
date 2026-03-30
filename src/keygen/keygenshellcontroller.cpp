#include "keygenshellcontroller.h"

#include <QDateTime>
#include <QFileDialog>
#include <QMenu>
#include <QMenuBar>
#include <QRegularExpression>
#include <QStatusBar>

#include "keycsvexporter.h"
#include "keygensettingsdialog.h"
#include "keygenconfig.h"
#include "keylistcontroller.h"
#include "organisationlistcontroller.h"

namespace app::keygen
{
QString KeyGenShellController::safeFileStem(QString value)
{
    value.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]+")), QStringLiteral("_"));
    return value.trimmed();
}

QString KeyGenShellController::noticeText(Notice notice)
{
    switch (notice)
    {
    case Notice::OrganisationActionDone:
        return QStringLiteral("Операция с организациями выполнена");
    case Notice::KeyActionDone:
        return QStringLiteral("Операция с ключом выполнена");
    case Notice::NetworkNoResponse:
        return QStringLiteral("Ошибка сети: нет ответа от API");
    case Notice::KeyReady:
        return QStringLiteral("Ключ готов");
    case Notice::KeyCopied:
        return QStringLiteral("Ключ скопирован в буфер обмена");
    case Notice::SettingsSaved:
        return QStringLiteral("Настройки генератора сохранены");
    case Notice::NoExportData:
        return QStringLiteral("Нет данных для экспорта");
    case Notice::CsvExported:
        return QStringLiteral("CSV экспортирован");
    }

    return QString();
}

int KeyGenShellController::noticeTimeoutMs(Notice notice)
{
    switch (notice)
    {
    case Notice::NetworkNoResponse:
    case Notice::SettingsSaved:
        return 10000;
    case Notice::OrganisationActionDone:
    case Notice::KeyActionDone:
    case Notice::KeyCopied:
    case Notice::NoExportData:
    case Notice::CsvExported:
        return 6000;
    case Notice::KeyReady:
        return 3000;
    }

    return 6000;
}

KeyGenShellController::MenuHandles KeyGenShellController::setupMenu(const MenuArgs& args) const
{
    MenuHandles handles;
    if (args.menuBar == nullptr)
        return handles;

    QMenu* settingsMenu = args.menuBar->addMenu(QStringLiteral("Настройки"));
    QAction* settingsAction = settingsMenu->addAction(QStringLiteral("Параметры генератора..."));
    QObject::connect(settingsAction, &QAction::triggered, args.parent, [openSettings = args.openSettings]() {
        if (openSettings)
            openSettings();
    });
    QAction* manageTokensAction = settingsMenu->addAction(QStringLiteral("Токены API..."));
    handles.manageTokensAction = manageTokensAction;
    QObject::connect(manageTokensAction, &QAction::triggered, args.parent, [manageTokens = args.manageTokens]() {
        if (manageTokens)
            manageTokens();
    });

    QMenu* actionsMenu = args.menuBar->addMenu(QStringLiteral("Действия"));
    QAction* refreshAction = actionsMenu->addAction(QStringLiteral("Обновить организации"));
    handles.refreshOrganisationsAction = refreshAction;
    QObject::connect(refreshAction, &QAction::triggered, args.parent, [refresh = args.refreshOrganisations]() {
        if (refresh)
            refresh();
    });
    QAction* exportAction = actionsMenu->addAction(QStringLiteral("Экспорт текущего списка ключей в CSV"));
    handles.exportVisibleKeysAction = exportAction;
    QObject::connect(exportAction, &QAction::triggered, args.parent, [exportKeys = args.exportVisibleKeys]() {
        if (exportKeys)
            exportKeys();
    });

    return handles;
}

bool KeyGenShellController::openSettingsDialog(const OpenSettingsArgs& args) const
{
    if (args.config == nullptr)
        return false;

    KeyGenSettingsDialog dialog(*args.config, args.parent);
    if (dialog.exec() != QDialog::Accepted)
        return false;

    *args.config = dialog.config();
    args.config->Save();
    if (args.applyConfig)
        args.applyConfig(true);
    showNotice(args.statusBar, Notice::SettingsSaved);
    return true;
}

void KeyGenShellController::applyConfig(const ApplyConfigArgs& args) const
{
    if (args.config == nullptr || args.db == nullptr)
        return;

    args.db->setConnectionSettings(args.config->requesterSettings());

    if (args.localGenerationMode)
    {
        if (args.clearOrganisationState)
            args.clearOrganisationState();
        if (args.statusBar != nullptr)
        {
            args.statusBar->showMessage(
                QStringLiteral("Локальный режим: список организаций скрыт, ключи генерируются по введённым полям"),
                8000);
        }
    }
    else if (!args.config->canUseApi())
    {
        if (args.clearOrganisationState)
            args.clearOrganisationState();
        if (args.statusBar != nullptr)
        {
            args.statusBar->showMessage(
                QStringLiteral("API недоступен: %1").arg(args.config->apiValidationError()),
                10000);
        }
    }
    else if (args.reloadData && args.reloadOrganisations)
    {
        if (args.clearOrganisationState)
            args.clearOrganisationState();
        args.reloadOrganisations();
    }

    if (args.generateKey)
        args.generateKey();
    if (args.updateActionAvailability)
        args.updateActionAvailability();
}

void KeyGenShellController::clearOrganisationState(const ClearOrganisationStateArgs& args) const
{
    if (args.organisationListController != nullptr)
    {
        args.organisationListController->clearSelection();
        args.organisationListController->clear();
    }

    clearKeyTable({args.keyListController, args.updateActionAvailability});
}

void KeyGenShellController::clearKeyTable(const ClearKeyTableArgs& args) const
{
    if (args.keyListController != nullptr)
        args.keyListController->clear();
    if (args.updateActionAvailability)
        args.updateActionAvailability();
}

bool KeyGenShellController::exportVisibleKeysToCsv(const ExportArgs& args) const
{
    if (args.keyListController == nullptr || args.keys == nullptr)
        return false;

    const QVector<int> sourceRows = args.keyListController->visibleSourceRows();
    if (sourceRows.isEmpty())
    {
        showNotice(args.statusBar, Notice::NoExportData);
        return false;
    }

    const QString organisationName =
        args.organisationNameEdit == nullptr ? QString() : args.organisationNameEdit->text().trimmed();
    const QString orgName = organisationName.isEmpty()
        ? QStringLiteral("keys")
        : safeFileStem(organisationName);
    const QString suggested =
        QStringLiteral("Ключи_%1_%2.csv")
            .arg(orgName)
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));

    const QString filePath = QFileDialog::getSaveFileName(
        args.parent,
        QStringLiteral("Экспорт списка ключей"),
        suggested,
        QStringLiteral("CSV (*.csv)"));
    if (filePath.isEmpty())
        return false;

    QString error;
    if (!KeyCsvExporter::Export(filePath, *args.keys, sourceRows, &error))
    {
        if (args.statusBar != nullptr)
            args.statusBar->showMessage(error, 10000);
        return false;
    }

    showNotice(args.statusBar, Notice::CsvExported);
    return true;
}

bool KeyGenShellController::validateApiReady(const QString& actionName,
                                             const KeyGenConfig& config,
                                             QStatusBar* statusBar) const
{
    const QString error = config.apiValidationError();
    if (error.isEmpty())
        return true;

    if (statusBar != nullptr)
        statusBar->showMessage(QStringLiteral("Невозможно выполнить %1: %2").arg(actionName, error), 10000);
    return false;
}

bool KeyGenShellController::validateGenerationReady(const KeyGenConfig& config, QStatusBar* statusBar) const
{
    const QString error = config.generationValidationError();
    if (error.isEmpty())
        return true;

    if (statusBar != nullptr)
        statusBar->showMessage(QStringLiteral("Невозможно сгенерировать ключ: %1").arg(error), 10000);
    return false;
}

void KeyGenShellController::showNotice(QStatusBar* statusBar, Notice notice) const
{
    if (statusBar == nullptr)
        return;
    statusBar->showMessage(noticeText(notice), noticeTimeoutMs(notice));
}

void KeyGenShellController::showError(QStatusBar* statusBar, const QString& reason) const
{
    if (statusBar == nullptr)
        return;
    statusBar->showMessage(QStringLiteral("Ошибка: %1").arg(reason), 10000);
}
} // namespace app::keygen

