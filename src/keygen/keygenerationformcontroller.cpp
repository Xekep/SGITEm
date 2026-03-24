#include "keygenerationformcontroller.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDateEdit>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QTableWidget>

#include "keygen.h"
#include "keygenconfig.h"

namespace app::keygen
{
namespace
{
QString wrapKeyForClipboard(const QString& key)
{
    QString wrappedText;
    for (int i = 0; i < key.size(); i += 64)
        wrappedText.append(QStringLiteral("\n%1").arg(key.mid(i, 64)));
    return QStringLiteral("----- BEGIN KEY -----%1\n----- END KEY -----").arg(wrappedText);
}
} // namespace

void KeyGenerationFormController::Bind(const Widgets& widgets)
{
    widgets_ = widgets;
}

void KeyGenerationFormController::ApplyProfileSelection(int index) const
{
    if (widgets_.optionsTable == nullptr || index == 0)
        return;

    widgets_.optionsTable->blockSignals(true);
    for (int i = 0; i < widgets_.optionsTable->rowCount(); ++i)
    {
        const bool checked = index == 2 || (index == 1 && (i == 2 || i == 8)) || (index == 3 && i == 8);
        widgets_.optionsTable->item(i, 1)->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
    }
    widgets_.optionsTable->blockSignals(false);
}

KeyGenerationFormController::GenerationResult KeyGenerationFormController::Generate(const KeyGenConfig& config) const
{
    GenerationResult result;
    result.error = config.generationValidationError();
    if (!result.error.isEmpty())
        return result;

    result.configValid = true;
    result.inputValid = IsInputReady();
    if (!result.inputValid)
        return result;

    KeyGenerator keyGenerator;
    keyGenerator.SetOptions(CollectOptions());
    keyGenerator.SetOrganisationName(widgets_.lineOrg->text());
    keyGenerator.SetHWID(widgets_.lineHwid->text());
    keyGenerator.SetOrganisationID(widgets_.orgId->text().toInt());
    keyGenerator.SetExpireDate(
        widgets_.expireCheckBox->isChecked() ? widgets_.expireDateEdit->date().toString(QStringLiteral("dd-MM-yyyy"))
                                             : QString());

    result.generatedKey = keyGenerator.BuildKey(config, &result.error);
    return result;
}

KeyGenerationFormController::ClipboardCheckResult KeyGenerationFormController::CheckClipboardKey(
    const QString& clipboardText,
    const KeyGenConfig& config) const
{
    ClipboardCheckResult result;

    QString keyString = clipboardText;
    keyString.replace(QRegularExpression(QStringLiteral("[-]+ (.*) [-]+")), QString());
    keyString.remove(QLatin1Char('\n'));

    const QRegularExpression re(
        QStringLiteral("((?:[A-Za-z0-9+/]{4})*(?:[A-Za-z0-9+/]{2}==|[A-Za-z0-9+/]{3}=|[A-Za-z0-9+/]{4}))"));
    const QRegularExpressionMatch match = re.match(keyString);
    if (!match.hasMatch())
    {
        result.error = QStringLiteral("Ключ в буфере обмена не найден");
        return result;
    }

    KeyGenerator keyGenerator;
    if (!keyGenerator.ParseKey(match.captured(0), config, &result.error))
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

KeyInfo KeyGenerationFormController::BuildKeyInfo() const
{
    KeyInfo keyInfo;
    keyInfo.SN = widgets_.optionsTable->item(0, 1)->checkState() == Qt::Checked;
    keyInfo.Thresholds = widgets_.optionsTable->item(1, 1)->checkState() == Qt::Checked;
    keyInfo.LifeCounter = widgets_.optionsTable->item(2, 1)->checkState() == Qt::Checked;
    keyInfo.SensorType = widgets_.optionsTable->item(3, 1)->checkState() == Qt::Checked;
    keyInfo.DeviceClass = widgets_.optionsTable->item(4, 1)->checkState() == Qt::Checked;
    keyInfo.SysInfo = widgets_.optionsTable->item(5, 1)->checkState() == Qt::Checked;
    keyInfo.TempThresholds = widgets_.optionsTable->item(6, 1)->checkState() == Qt::Checked;
    keyInfo.TempCompensation = widgets_.optionsTable->item(7, 1)->checkState() == Qt::Checked;
    keyInfo.Calibration = widgets_.optionsTable->item(8, 1)->checkState() == Qt::Checked;
    keyInfo.OrgID = widgets_.orgId->text().toInt();
    keyInfo.HWID = widgets_.lineHwid->text().trimmed();
    keyInfo.Expire = widgets_.expireCheckBox->isChecked();
    keyInfo.Comment = widgets_.lineComment->text().trimmed();
    keyInfo.ExpireDate = widgets_.expireCheckBox->isChecked()
        ? widgets_.expireDateEdit->date().toString(QStringLiteral("dd-MM-yyyy"))
        : QString();
    return keyInfo;
}

void KeyGenerationFormController::FillFromKey(const KeyInfo& keyInfo) const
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
    widgets_.optionsTable->item(0, 1)->setCheckState(keyInfo.SN ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(1, 1)->setCheckState(keyInfo.Thresholds ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(2, 1)->setCheckState(keyInfo.LifeCounter ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(3, 1)->setCheckState(keyInfo.SensorType ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(4, 1)->setCheckState(keyInfo.DeviceClass ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(5, 1)->setCheckState(keyInfo.SysInfo ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(6, 1)->setCheckState(keyInfo.TempThresholds ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(7, 1)->setCheckState(keyInfo.TempCompensation ? Qt::Checked : Qt::Unchecked);
    widgets_.optionsTable->item(8, 1)->setCheckState(keyInfo.Calibration ? Qt::Checked : Qt::Unchecked);

    widgets_.optionsTable->blockSignals(false);
    widgets_.expireCheckBox->blockSignals(false);
    widgets_.expireDateEdit->blockSignals(false);
    widgets_.lineHwid->blockSignals(false);
    widgets_.lineComment->blockSignals(false);
}

void KeyGenerationFormController::CopyGeneratedKeyToClipboard() const
{
    QApplication::clipboard()->setText(wrapKeyForClipboard(widgets_.generatedKey->toPlainText()));
}

void KeyGenerationFormController::ClearGeneratedKey() const
{
    widgets_.generatedKey->clear();
}

void KeyGenerationFormController::SetGeneratedKey(const QString& generatedKey) const
{
    widgets_.generatedKey->setPlainText(generatedKey);
}

bool KeyGenerationFormController::HasGeneratedKey() const
{
    return widgets_.generatedKey != nullptr && !widgets_.generatedKey->toPlainText().isEmpty();
}

bool KeyGenerationFormController::IsInputReady() const
{
    return widgets_.lineOrg != nullptr &&
           widgets_.orgId != nullptr &&
           widgets_.lineHwid != nullptr &&
           !widgets_.lineOrg->text().isEmpty() &&
           !widgets_.orgId->text().isEmpty() &&
           KeyGenerator::IsValidHwid(widgets_.lineHwid->text());
}

void KeyGenerationFormController::SetGenerateEnabled(bool enabled) const
{
    widgets_.generateButton->setEnabled(enabled);
}

void KeyGenerationFormController::SetCheckEnabled(bool enabled) const
{
    widgets_.checkKeyButton->setEnabled(enabled);
}

void KeyGenerationFormController::SetCopyEnabled(bool enabled) const
{
    widgets_.copyKeyButton->setEnabled(enabled);
}

void KeyGenerationFormController::SetAddToDbEnabled(bool enabled) const
{
    widgets_.addKeyToDbButton->setEnabled(enabled);
}

QMap<KeyGenerator::Option, bool> KeyGenerationFormController::CollectOptions() const
{
    return {
        {KeyGenerator::SN, widgets_.optionsTable->item(0, 1)->checkState() == Qt::Checked},
        {KeyGenerator::Thresholds, widgets_.optionsTable->item(1, 1)->checkState() == Qt::Checked},
        {KeyGenerator::LifeCounter, widgets_.optionsTable->item(2, 1)->checkState() == Qt::Checked},
        {KeyGenerator::SensorType, widgets_.optionsTable->item(3, 1)->checkState() == Qt::Checked},
        {KeyGenerator::DeviceClass, widgets_.optionsTable->item(4, 1)->checkState() == Qt::Checked},
        {KeyGenerator::SysInfo, widgets_.optionsTable->item(5, 1)->checkState() == Qt::Checked},
        {KeyGenerator::TempThresholds, widgets_.optionsTable->item(6, 1)->checkState() == Qt::Checked},
        {KeyGenerator::TempCompensation, widgets_.optionsTable->item(7, 1)->checkState() == Qt::Checked},
        {KeyGenerator::Calibration, widgets_.optionsTable->item(8, 1)->checkState() == Qt::Checked}
    };
}
} // namespace app::keygen
