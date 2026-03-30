#include "keygenerationformcontroller.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDateEdit>
#include <QHeaderView>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>

#include "keygen.h"
#include "keygenconfig.h"

namespace app::keygen
{
namespace
{
QStringList optionLabels()
{
    return {
        QStringLiteral("Заводской номер"),
        QStringLiteral("Пороги"),
        QStringLiteral("Время жизни"),
        QStringLiteral("Тип прибора"),
        QStringLiteral("Класс прибора"),
        QStringLiteral("Системные настройки"),
        QStringLiteral("Температурные пороги"),
        QStringLiteral("Температурная компенсация"),
        QStringLiteral("Градуировка")
    };
}

QString wrapKeyForClipboard(const QString& key)
{
    QString wrappedText;
    for (int i = 0; i < key.size(); i += 64)
        wrappedText.append(QStringLiteral("\n%1").arg(key.mid(i, 64)));
    return QStringLiteral("----- BEGIN KEY -----%1\n----- END KEY -----").arg(wrappedText);
}
} // namespace

void KeyGenerationFormController::bind(const Widgets& widgets)
{
    widgets_ = widgets;
}

void KeyGenerationFormController::initializeFormUi() const
{
    initializeFieldDecorations();
    initializeProfileCombo();
    initializeOptionsTable();

    if (widgets_.expireDateEdit != nullptr && widgets_.expireCheckBox != nullptr)
        widgets_.expireDateEdit->setEnabled(widgets_.expireCheckBox->isChecked());
}

void KeyGenerationFormController::applyProfileSelection(int index) const
{
    if (widgets_.optionsTable == nullptr || index == 0)
        return;

    widgets_.optionsTable->blockSignals(true);
    for (int row = 0; row < widgets_.optionsTable->rowCount(); ++row)
    {
        const bool checked = index == 2 || (index == 1 && (row == 2 || row == 8)) || (index == 3 && row == 8);
        widgets_.optionsTable->item(row, kOptionTextColumn)->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
    }
    widgets_.optionsTable->blockSignals(false);
}

KeyGenerationFormController::GenerationResult KeyGenerationFormController::generate(const KeyGenConfig& config) const
{
    GenerationResult result;
    result.error = config.generationValidationError();
    if (!result.error.isEmpty())
        return result;

    result.configValid = true;
    result.inputValid = isInputReady();
    if (!result.inputValid)
        return result;

    KeyGenerator keyGenerator;
    keyGenerator.SetOptions(collectOptions());
    keyGenerator.SetOrganisationName(widgets_.lineOrg->text());
    keyGenerator.SetHWID(widgets_.lineHwid->text());
    keyGenerator.SetOrganisationID(widgets_.orgId->text().toInt());
    keyGenerator.SetExpireDate(
        widgets_.expireCheckBox->isChecked() ? widgets_.expireDateEdit->date().toString(QStringLiteral("dd-MM-yyyy"))
                                             : QString());

    result.generatedKey = keyGenerator.BuildKey(config, &result.error);
    return result;
}

QString KeyGenerationFormController::extractKeyPayload(const QString& text, QString* error)
{
    QString keyString = text;
    keyString.replace(QRegularExpression(QStringLiteral("[-]+ (.*) [-]+")), QString());
    keyString.remove(QLatin1Char('\n'));

    const QRegularExpression re(
        QStringLiteral("((?:[A-Za-z0-9+/]{4})*(?:[A-Za-z0-9+/]{2}==|[A-Za-z0-9+/]{3}=|[A-Za-z0-9+/]{4}))"));
    const QRegularExpressionMatch match = re.match(keyString);
    if (!match.hasMatch())
    {
        if (error != nullptr)
            *error = QStringLiteral("Ключ в буфере обмена не найден");
        return QString();
    }

    return match.captured(0);
}

KeyGenerationFormController::ClipboardCheckResult KeyGenerationFormController::checkClipboardKey(
    const QString& clipboardText,
    const KeyGenConfig& config) const
{
    ClipboardCheckResult result;

    const QString keyPayload = extractKeyPayload(clipboardText, &result.error);
    if (keyPayload.isEmpty())
        return result;

    KeyGenerator keyGenerator;
    if (!keyGenerator.ParseKey(keyPayload, config, &result.error))
        return result;

    ParsedKeyDetails details;
    details.organisationName = keyGenerator.GetOrganisationName();
    details.organisationId = keyGenerator.GetOrganisationID();
    details.hwid = keyGenerator.GetHWID();
    details.expireDate = keyGenerator.GetExpireDate();
    result.success = true;
    result.details = details;
    return result;
}

KeyInfo KeyGenerationFormController::buildKeyInfo() const
{
    KeyInfo keyInfo;
    keyInfo.SN = widgets_.optionsTable->item(0, kOptionTextColumn)->checkState() == Qt::Checked;
    keyInfo.Thresholds = widgets_.optionsTable->item(1, kOptionTextColumn)->checkState() == Qt::Checked;
    keyInfo.LifeCounter = widgets_.optionsTable->item(2, kOptionTextColumn)->checkState() == Qt::Checked;
    keyInfo.SensorType = widgets_.optionsTable->item(3, kOptionTextColumn)->checkState() == Qt::Checked;
    keyInfo.DeviceClass = widgets_.optionsTable->item(4, kOptionTextColumn)->checkState() == Qt::Checked;
    keyInfo.SysInfo = widgets_.optionsTable->item(5, kOptionTextColumn)->checkState() == Qt::Checked;
    keyInfo.TempThresholds = widgets_.optionsTable->item(6, kOptionTextColumn)->checkState() == Qt::Checked;
    keyInfo.TempCompensation = widgets_.optionsTable->item(7, kOptionTextColumn)->checkState() == Qt::Checked;
    keyInfo.Calibration = widgets_.optionsTable->item(8, kOptionTextColumn)->checkState() == Qt::Checked;
    keyInfo.OrgID = widgets_.orgId->text().toInt();
    keyInfo.HWID = widgets_.lineHwid->text().trimmed();
    keyInfo.Expire = widgets_.expireCheckBox->isChecked();
    keyInfo.Comment = widgets_.lineComment->text().trimmed();
    keyInfo.ExpireDate = widgets_.expireCheckBox->isChecked()
        ? widgets_.expireDateEdit->date().toString(QStringLiteral("dd-MM-yyyy"))
        : QString();
    return keyInfo;
}

void KeyGenerationFormController::fillFromKey(const KeyInfo& keyInfo) const
{
    widgets_.optionsTable->blockSignals(true);
    widgets_.expireCheckBox->blockSignals(true);
    widgets_.expireDateEdit->blockSignals(true);
    widgets_.lineHwid->blockSignals(true);
    widgets_.lineComment->blockSignals(true);

    widgets_.lineHwid->setText(keyInfo.HWID);
    widgets_.lineComment->setText(keyInfo.Comment);

    if (keyInfo.Expire)
    {
        widgets_.expireDateEdit->setDate(QDate::fromString(keyInfo.ExpireDate, QStringLiteral("yyyy-MM-dd")));
        widgets_.expireCheckBox->setCheckState(Qt::Checked);
    }
    else
    {
        widgets_.expireCheckBox->setCheckState(Qt::Unchecked);
    }

    widgets_.profileCombo->setCurrentIndex(0);
    widgets_.optionsTable->item(0, kOptionTextColumn)->setCheckState(keyInfo.SN ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(1, kOptionTextColumn)->setCheckState(keyInfo.Thresholds ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(2, kOptionTextColumn)->setCheckState(keyInfo.LifeCounter ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(3, kOptionTextColumn)->setCheckState(keyInfo.SensorType ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(4, kOptionTextColumn)->setCheckState(keyInfo.DeviceClass ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(5, kOptionTextColumn)->setCheckState(keyInfo.SysInfo ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(6, kOptionTextColumn)->setCheckState(keyInfo.TempThresholds ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(7, kOptionTextColumn)->setCheckState(keyInfo.TempCompensation ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(8, kOptionTextColumn)->setCheckState(keyInfo.Calibration ? Qt::Checked : Qt::Unchecked);

    widgets_.optionsTable->blockSignals(false);
    widgets_.expireCheckBox->blockSignals(false);
    widgets_.expireDateEdit->blockSignals(false);
    widgets_.lineHwid->blockSignals(false);
    widgets_.lineComment->blockSignals(false);
}

void KeyGenerationFormController::copyGeneratedKeyToClipboard() const
{
    QApplication::clipboard()->setText(wrapKeyForClipboard(widgets_.generatedKey->toPlainText()));
}

void KeyGenerationFormController::clearGeneratedKey() const
{
    widgets_.generatedKey->clear();
}

void KeyGenerationFormController::setGeneratedKey(const QString& generatedKey) const
{
    widgets_.generatedKey->setPlainText(generatedKey);
}

bool KeyGenerationFormController::hasGeneratedKey() const
{
    return widgets_.generatedKey != nullptr && !widgets_.generatedKey->toPlainText().isEmpty();
}

bool KeyGenerationFormController::isInputReady() const
{
    const int organisationId = widgets_.orgId == nullptr ? 0 : widgets_.orgId->text().toInt();
    return widgets_.lineOrg != nullptr &&
           widgets_.orgId != nullptr &&
           widgets_.lineHwid != nullptr &&
           !widgets_.lineOrg->text().trimmed().isEmpty() &&
           organisationId > 0 &&
           KeyGenerator::IsValidHwid(widgets_.lineHwid->text());
}

void KeyGenerationFormController::setGenerateEnabled(bool enabled) const
{
    widgets_.generateButton->setEnabled(enabled);
}

void KeyGenerationFormController::setCheckEnabled(bool enabled) const
{
    widgets_.checkKeyButton->setEnabled(enabled);
}

void KeyGenerationFormController::setCopyEnabled(bool enabled) const
{
    widgets_.copyKeyButton->setEnabled(enabled);
}

void KeyGenerationFormController::setAddToDbEnabled(bool enabled) const
{
    widgets_.addKeyToDbButton->setEnabled(enabled);
}

QMap<KeyGenerator::Option, bool> KeyGenerationFormController::collectOptions() const
{
    return {
        {KeyGenerator::SN, widgets_.optionsTable->item(0, kOptionTextColumn)->checkState() == Qt::Checked},
        {KeyGenerator::Thresholds, widgets_.optionsTable->item(1, kOptionTextColumn)->checkState() == Qt::Checked},
        {KeyGenerator::LifeCounter, widgets_.optionsTable->item(2, kOptionTextColumn)->checkState() == Qt::Checked},
        {KeyGenerator::SensorType, widgets_.optionsTable->item(3, kOptionTextColumn)->checkState() == Qt::Checked},
        {KeyGenerator::DeviceClass, widgets_.optionsTable->item(4, kOptionTextColumn)->checkState() == Qt::Checked},
        {KeyGenerator::SysInfo, widgets_.optionsTable->item(5, kOptionTextColumn)->checkState() == Qt::Checked},
        {KeyGenerator::TempThresholds, widgets_.optionsTable->item(6, kOptionTextColumn)->checkState() == Qt::Checked},
        {KeyGenerator::TempCompensation, widgets_.optionsTable->item(7, kOptionTextColumn)->checkState() == Qt::Checked},
        {KeyGenerator::Calibration, widgets_.optionsTable->item(8, kOptionTextColumn)->checkState() == Qt::Checked}
    };
}

void KeyGenerationFormController::initializeOptionsTable() const
{
    if (widgets_.optionsTable == nullptr)
        return;

    widgets_.optionsTable->setColumnCount(kOptionsColumnCount);
    widgets_.optionsTable->setSelectionMode(QAbstractItemView::SingleSelection);
    widgets_.optionsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    widgets_.optionsTable->horizontalHeader()->hide();
    widgets_.optionsTable->horizontalHeader()->setStretchLastSection(true);
    widgets_.optionsTable->hideColumn(0);
    widgets_.optionsTable->setSelectionMode(QAbstractItemView::NoSelection);

    const QStringList labels = optionLabels();
    widgets_.optionsTable->setRowCount(labels.size());
    for (int row = 0; row < labels.size(); ++row)
    {
        auto* item = new QTableWidgetItem(labels.at(row));
        item->setFlags(item->flags() & ~Qt::ItemIsEditable);
        item->setCheckState(Qt::Unchecked);
        widgets_.optionsTable->setItem(row, kOptionTextColumn, item);
    }
    widgets_.optionsTable->resizeColumnsToContents();
}

void KeyGenerationFormController::initializeProfileCombo() const
{
    if (widgets_.profileCombo == nullptr)
        return;

    widgets_.profileCombo->clear();
    widgets_.profileCombo->addItem(QStringLiteral("Нет профиля"));
    widgets_.profileCombo->addItem(QStringLiteral("Ремонт"));
    widgets_.profileCombo->addItem(QStringLiteral("Производство"));
    widgets_.profileCombo->addItem(QStringLiteral("Градуировка"));
}

void KeyGenerationFormController::initializeFieldDecorations() const
{
    if (widgets_.lineOrg != nullptr)
    {
        widgets_.lineOrg->setPlaceholderText(QStringLiteral("Название организации"));
        widgets_.lineOrg->setToolTip(QStringLiteral("Название организации"));
    }
    if (widgets_.lineHwid != nullptr)
    {
        widgets_.lineHwid->setPlaceholderText(QStringLiteral("ID машины"));
        widgets_.lineHwid->setToolTip(QStringLiteral("Идентификатор машины для привязки ключа"));
    }
    if (widgets_.generatedKey != nullptr)
    {
        widgets_.generatedKey->setPlaceholderText(QStringLiteral("Поле для сгенерированного ключа"));
        widgets_.generatedKey->setToolTip(QStringLiteral("Текст сгенерированного ключа"));
    }
    if (widgets_.orgId != nullptr)
    {
        widgets_.orgId->setPlaceholderText(QStringLiteral("ID организации"));
        widgets_.orgId->setToolTip(QStringLiteral("ID организации"));
    }
    if (widgets_.lineComment != nullptr)
    {
        widgets_.lineComment->setPlaceholderText(QStringLiteral("Комментарий"));
        widgets_.lineComment->setToolTip(QStringLiteral("Комментарий к выпуску"));
    }
    if (widgets_.checkKeyButton != nullptr)
        widgets_.checkKeyButton->setToolTip(QStringLiteral("Проверить ключ из буфера обмена"));
    if (widgets_.copyKeyButton != nullptr)
        widgets_.copyKeyButton->setToolTip(QStringLiteral("Копировать ключ в буфер обмена"));
}
} // namespace app::keygen
