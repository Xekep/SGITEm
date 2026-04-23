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

namespace app::keygen
{
namespace
{
constexpr KeyCapability capabilityForRow(int row)
{
    switch (row)
    {
    case 0: return KeyCapability::SerialNumber;
    case 1: return KeyCapability::Thresholds;
    case 2: return KeyCapability::SensorResource;
    case 3: return KeyCapability::SensorType;
    case 4: return KeyCapability::DeviceClass;
    case 5: return KeyCapability::SystemInfo;
    case 6: return KeyCapability::TempThresholds;
    case 7: return KeyCapability::TempCompensation;
    case 8: return KeyCapability::Calibration;
    default: return KeyCapability::None;
    }
}

QStringList optionLabels()
{
    return {
        QStringLiteral("Заводской номер"),
        QStringLiteral("Пороги"),
        QStringLiteral("Ресурс сенсора"),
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

    if (widgets_.expireDateEdit != nullptr)
        widgets_.expireDateEdit->setEnabled(true);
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

KeyBuildRequest KeyGenerationFormController::buildRequest() const
{
    KeyBuildRequest request;
    request.organisationName = widgets_.lineOrg == nullptr ? QString() : widgets_.lineOrg->text().trimmed();
    request.organisationId = widgets_.orgId == nullptr ? 0 : widgets_.orgId->text().toInt();
    request.hwid = widgets_.lineHwid == nullptr ? QString() : widgets_.lineHwid->text().trimmed();
    request.expireDate =
        widgets_.expireCheckBox != nullptr && widgets_.expireDateEdit != nullptr && widgets_.expireCheckBox->isChecked()
            ? widgets_.expireDateEdit->date().toString(QStringLiteral("dd-MM-yyyy"))
            : QString();
    request.capabilitiesMask = collectCapabilitiesMask();
    return request;
}

QString KeyGenerationFormController::inputValidationError() const
{
    if (widgets_.lineOrg == nullptr || widgets_.lineOrg->text().trimmed().isEmpty())
        return QStringLiteral("Не заполнено название организации");

    if (widgets_.orgId == nullptr || widgets_.orgId->text().trimmed().isEmpty())
        return QStringLiteral("Не заполнен ID организации");

    const int organisationId = widgets_.orgId == nullptr ? 0 : widgets_.orgId->text().toInt();
    if (organisationId <= 0)
        return QStringLiteral("ID организации должен быть положительным");

    if (widgets_.lineHwid == nullptr || widgets_.lineHwid->text().trimmed().isEmpty())
        return QStringLiteral("Не заполнен HWID");

    static const QRegularExpression hwidExpression(QStringLiteral("^[0-9a-f]{40}$"));
    if (!hwidExpression.match(widgets_.lineHwid->text().trimmed()).hasMatch())
        return QStringLiteral("HWID должен содержать 40 символов в нижнем hex-формате");

    return QString();
}

KeyInfo KeyGenerationFormController::buildKeyInfo() const
{
    KeyInfo keyInfo;
    keyInfo.CapabilitiesMask = collectCapabilitiesMask();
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
    for (int row = 0; row < widgets_.optionsTable->rowCount(); ++row)
    {
        const KeyCapability capability = capabilityForRow(row);
        auto* item = widgets_.optionsTable->item(row, kOptionTextColumn);
        if (capability == KeyCapability::None || item == nullptr)
            continue;
        item->setCheckState(hasCapability(keyInfo.CapabilitiesMask, capability) ? Qt::Checked : Qt::Unchecked);
    }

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
    return inputValidationError().isEmpty();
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

KeyCapabilitiesMask KeyGenerationFormController::collectCapabilitiesMask() const
{
    KeyCapabilitiesMask mask = 0;
    if (widgets_.optionsTable == nullptr)
        return mask;

    for (int row = 0; row < widgets_.optionsTable->rowCount(); ++row)
    {
        const KeyCapability capability = capabilityForRow(row);
        auto* item = widgets_.optionsTable->item(row, kOptionTextColumn);
        if (capability == KeyCapability::None || item == nullptr)
            continue;
        setCapability(mask, capability, item->checkState() == Qt::Checked);
    }

    return mask;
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
} // namespace app::keygen

