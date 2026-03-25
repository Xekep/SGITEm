#include "keygenshellcontroller.h"

#include <QDateTime>
#include <QFileDialog>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QRegularExpression>
#include <QStatusBar>

#include "keycsvexporter.h"
#include "keygensettingsdialog.h"
#include "keygenconfig.h"
#include "keylistcontroller.h"
#include "organisationlistcontroller.h"

namespace app::keygen
{
QString KeyGenShellController::SafeFileStem(QString value)
{
    value.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]+")), QStringLiteral("_"));
    return value.trimmed();
}

QString KeyGenShellController::NoticeText(Notice notice)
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

int KeyGenShellController::NoticeTimeoutMs(Notice notice)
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

void KeyGenShellController::SetupMenu(const MenuArgs& args) const
{
    if (args.menuBar == nullptr)
        return;

    QMenu* settingsMenu = args.menuBar->addMenu(QStringLiteral("Настройки"));
    QAction* settingsAction = settingsMenu->addAction(QStringLiteral("Параметры генератора..."));
    QObject::connect(settingsAction, &QAction::triggered, args.parent, [openSettings = args.openSettings]() {
        if (openSettings)
            openSettings();
    });

    QMenu* actionsMenu = args.menuBar->addMenu(QStringLiteral("Действия"));
    QAction* refreshAction = actionsMenu->addAction(QStringLiteral("Обновить организации"));
    QObject::connect(refreshAction, &QAction::triggered, args.parent, [refresh = args.refreshOrganisations]() {
        if (refresh)
            refresh();
    });
    QAction* exportAction = actionsMenu->addAction(QStringLiteral("Экспорт текущего списка ключей в CSV"));
    QObject::connect(exportAction, &QAction::triggered, args.parent, [exportKeys = args.exportVisibleKeys]() {
        if (exportKeys)
            exportKeys();
    });

    QMenu* helpMenu = args.menuBar->addMenu(QStringLiteral("Справка"));
    QAction* deployGuideAction = helpMenu->addAction(QStringLiteral("Развёртывание API"));
    QObject::connect(deployGuideAction, &QAction::triggered, args.parent, [parent = args.parent]() {
        QMessageBox::information(
            parent,
            QStringLiteral("Развёртывание API"),
            QStringLiteral(
                "1. Скопируй web/config.local.example.php в web/config.local.php.\n"
                "2. Выполни web/sgitemkeys.sql или migration_20260311.sql.\n"
                "3. Создай первый admin-токен через web/create_admin_token.php.\n"
                "4. Разверни API только по HTTPS.\n"
                "5. Настрой отдельные токены на чтение, выпуск и удаление."));
    });
}

bool KeyGenShellController::OpenSettingsDialog(const OpenSettingsArgs& args) const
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
    ShowNotice(args.statusBar, Notice::SettingsSaved);
    return true;
}

void KeyGenShellController::ApplyConfig(const ApplyConfigArgs& args) const
{
    if (args.config == nullptr || args.db == nullptr)
        return;

    args.db->setConnectionSettings(args.config->requesterSettings());

    if (!args.config->canUseApi())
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
    else if (args.reloadOrganisations)
    {
        args.reloadOrganisations();
    }

    if (args.generateKey)
        args.generateKey();
    if (args.updateActionAvailability)
        args.updateActionAvailability();
}

void KeyGenShellController::ClearOrganisationState(const ClearOrganisationStateArgs& args) const
{
    if (args.organisationListController != nullptr)
    {
        args.organisationListController->ClearSelection();
        args.organisationListController->Clear();
    }
    if (args.orgIdEdit != nullptr)
        args.orgIdEdit->clear();
    if (args.organisationNameEdit != nullptr)
        args.organisationNameEdit->clear();
    if (args.hwidEdit != nullptr)
        args.hwidEdit->clear();
    if (args.commentEdit != nullptr)
        args.commentEdit->clear();

    ClearKeyTable({args.keyListController, args.updateActionAvailability});
}

void KeyGenShellController::ClearKeyTable(const ClearKeyTableArgs& args) const
{
    if (args.keyListController != nullptr)
        args.keyListController->Clear();
    if (args.updateActionAvailability)
        args.updateActionAvailability();
}

bool KeyGenShellController::ExportVisibleKeysToCsv(const ExportArgs& args) const
{
    if (args.keyListController == nullptr || args.keys == nullptr)
        return false;

    const QVector<int> sourceRows = args.keyListController->VisibleSourceRows();
    if (sourceRows.isEmpty())
    {
        ShowNotice(args.statusBar, Notice::NoExportData);
        return false;
    }

    const QString organisationName =
        args.organisationNameEdit == nullptr ? QString() : args.organisationNameEdit->text().trimmed();
    const QString orgName = organisationName.isEmpty()
        ? QStringLiteral("keys")
        : SafeFileStem(organisationName);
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

    ShowNotice(args.statusBar, Notice::CsvExported);
    return true;
}

bool KeyGenShellController::ValidateApiReady(const QString& actionName,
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

bool KeyGenShellController::ValidateGenerationReady(const KeyGenConfig& config, QStatusBar* statusBar) const
{
    const QString error = config.generationValidationError();
    if (error.isEmpty())
        return true;

    if (statusBar != nullptr)
        statusBar->showMessage(QStringLiteral("Невозможно сгенерировать ключ: %1").arg(error), 10000);
    return false;
}

void KeyGenShellController::ShowNotice(QStatusBar* statusBar, Notice notice) const
{
    if (statusBar == nullptr)
        return;
    statusBar->showMessage(NoticeText(notice), NoticeTimeoutMs(notice));
}

void KeyGenShellController::ShowError(QStatusBar* statusBar, const QString& reason) const
{
    if (statusBar == nullptr)
        return;
    statusBar->showMessage(QStringLiteral("Ошибка: %1").arg(reason), 10000);
}
} // namespace app::keygen
