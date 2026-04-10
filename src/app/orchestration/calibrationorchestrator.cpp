#include "app/orchestration/calibrationorchestrator.h"

#include <algorithm>

#include <QBrush>
#include <QItemSelectionModel>
#include <QObject>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>

#include "app/core/localenumeric.h"
#include "app/core/settings.h"
#include "app/ui/theme.h"
#include "app/core/utf8text.h"
#include "app/ui/widgets/richtextpushbutton.h"

namespace app::orchestration
{
namespace
{
enum GasType { Methane, CarbonMonoxide };
enum GasMixTable { GasMix1 = 0, GasMix2, GasMix3 };

template <class T>
struct TableItem {
    QTableWidgetItem* item;
    T value;
    bool ok;
};

template <typename T>
std::vector<TableItem<T>> getTableItems(QTableWidget* table, int row = 0)
{
    std::vector<TableItem<T>> items;
    const int columnCount = table == nullptr ? 0 : table->columnCount();
    items.reserve(columnCount);

    for (int i = 0; i < columnCount; ++i)
    {
        QTableWidgetItem* tableItem = table->item(row, i);
        if (tableItem == nullptr)
        {
            tableItem = new QTableWidgetItem();
            table->setItem(row, i, tableItem);
        }

        double parsedValue = 0.0;
        const bool ok = app::core::localenumeric::tryParseDouble(tableItem->text(), &parsedValue);
        const auto value = static_cast<T>(parsedValue);
        items.push_back({tableItem, value, ok});
    }

    return items;
}

void setItemColor(QTableWidgetItem* item, QColor color)
{
    if (item != nullptr)
        item->setBackground(QBrush(color));
}

void setGasMixTableItem(QTableWidget* table, int indexColumn, const QString& value)
{
    if (table == nullptr)
        return;

    auto* item = table->item(0, indexColumn);
    if (item == nullptr)
    {
        item = new QTableWidgetItem();
        table->setItem(0, indexColumn, item);
    }
    item->setText(value);
}
} // namespace

QString CalibrationOrchestrator::GasMixLabel(int gasMix) const
{
    switch (gasMix)
    {
    case GasMixTable::GasMix1:
        return QStringLiteral("ПГС 1");
    case GasMixTable::GasMix2:
        return QStringLiteral("ПГС 2");
    case GasMixTable::GasMix3:
        return QStringLiteral("ПГС 3");
    default:
        return QStringLiteral("ПГС");
    }
}

QString CalibrationOrchestrator::CalibrationButtonText(bool useSelectedRowsMode) const
{
    const QString prefix = useSelectedRowsMode
                               ? app::core::utf8::u8s(u8"Градуировать выбранные ")
                               : app::core::utf8::u8s(u8"Градуировать опрашиваемые ");
    return prefix + GasMixLabel(currentGasMix_);
}

QString CalibrationOrchestrator::CalibrationButtonRichText(bool useSelectedRowsMode) const
{
    const QString prefix = useSelectedRowsMode
                               ? app::core::utf8::u8s(u8"Градуировать выбранные ")
                               : app::core::utf8::u8s(u8"Градуировать опрашиваемые ");
    return prefix.toHtmlEscaped() + QStringLiteral("<b>%1</b>").arg(GasMixLabel(currentGasMix_).toHtmlEscaped());
}

void CalibrationOrchestrator::SetGasMixTableValues(const app::core::Settings& settings,
                                                   QTableWidget* methaneTable,
                                                   QTableWidget* carbonMonoxideTable) const
{
    setGasMixTableItem(methaneTable, GasMixTable::GasMix1, app::core::localenumeric::formatDouble(settings.Gas().methane.gasMix1));
    setGasMixTableItem(methaneTable, GasMixTable::GasMix2, app::core::localenumeric::formatDouble(settings.Gas().methane.gasMix2));
    setGasMixTableItem(methaneTable, GasMixTable::GasMix3, app::core::localenumeric::formatDouble(settings.Gas().methane.gasMix3));
    setGasMixTableItem(
        carbonMonoxideTable,
        GasMixTable::GasMix1,
        app::core::localenumeric::formatDouble(settings.Gas().carbonMonoxide.gasMix1));
    setGasMixTableItem(
        carbonMonoxideTable,
        GasMixTable::GasMix2,
        app::core::localenumeric::formatDouble(settings.Gas().carbonMonoxide.gasMix2));
}

void CalibrationOrchestrator::RefreshGasMixSelection(bool gasMix1Checked,
                                                     bool gasMix2Checked,
                                                     bool gasMix3Checked,
                                                     const std::function<void(bool)>& applyEnabledState,
                                                     const std::function<void()>& onStateChanged)
{
    if (!calibrationTableValid_)
    {
        if (applyEnabledState)
            applyEnabledState(false);
        if (onStateChanged)
            onStateChanged();
        return;
    }

    int selectedGasMix = currentGasMix_;
    if (gasMix1Checked)
        selectedGasMix = GasMixTable::GasMix1;
    if (gasMix2Checked)
        selectedGasMix = GasMixTable::GasMix2;
    if (gasMix3Checked)
        selectedGasMix = GasMixTable::GasMix3;

    if (currentGasMix_ != selectedGasMix && applyEnabledState)
        applyEnabledState(false);

    currentGasMix_ = selectedGasMix;
    if (applyEnabledState)
        applyEnabledState(true);
    if (onStateChanged)
        onStateChanged();
}

bool CalibrationOrchestrator::VerifyTables(app::core::Settings& settings,
                                           QTableWidget* methaneTable,
                                           QTableWidget* carbonMonoxideTable)
{
    const bool ok =
        VerifyCarbonMonoxideTable(settings, carbonMonoxideTable) &
        VerifyMethaneTable(settings, methaneTable);
    if (ok)
        settings.saveSettings();

    calibrationTableValid_ = ok;
    return ok;
}

void CalibrationOrchestrator::RefreshActionButtons(const ActionButtonsArgs& args) const
{
    if (args.temperatureCorrectionButton != nullptr)
        args.temperatureCorrectionButton->setEnabled(args.hasConnectedPolledDevice);

    if (args.calibrateButton == nullptr)
        return;

    int selectedRowsCount = 0;
    int eligibleSelectedCount = 0;
    if (args.selectionModel != nullptr)
    {
        const auto rows = args.selectionModel->selectedRows();
        selectedRowsCount = rows.count();
        for (const QModelIndex& idx : rows)
        {
            if (args.canCalibrateRow && args.canCalibrateRow(idx.row()))
                ++eligibleSelectedCount;
        }
    }

    const bool enabledByGas = args.calibrateButton->property("gas_enabled").toBool();
    int polledEligibleCount = 0;
    for (int row = 0; row < args.activePollDeviceCount; ++row)
    {
        if (args.canCalibrateRow && args.canCalibrateRow(row))
            ++polledEligibleCount;
    }

    const bool useSelectedRows = selectedRowsCount > 1;
    args.calibrateButton->setText(CalibrationButtonText(useSelectedRows));
    if (auto* richButton = dynamic_cast<app::ui::widgets::RichTextPushButton*>(args.calibrateButton))
        richButton->setRichText(CalibrationButtonRichText(useSelectedRows));

    const int targetCount = useSelectedRows ? eligibleSelectedCount : polledEligibleCount;
    const bool enabled = calibrationTableValid_ && enabledByGas && targetCount > 0;
    args.calibrateButton->setEnabled(enabled);

    if (!calibrationTableValid_)
    {
        args.calibrateButton->setToolTip(app::core::utf8::u8s(u8"Проверьте значения ПГС в таблицах: есть ошибки ввода."));
    }
    else if (!args.hasConnectedPolledDevice)
    {
        args.calibrateButton->setToolTip(app::core::utf8::u8s(u8"Нет опрашиваемых датчиков для градуировки."));
    }
    else
    {
        const QString pgs = GasMixLabel(currentGasMix_);
        args.calibrateButton->setToolTip(
            useSelectedRows
                ? app::core::utf8::u8s(u8"Градуировать выбранные ") + pgs
                : app::core::utf8::u8s(u8"Градуировать опрашиваемые ") + pgs);
    }
}

CalibrationOrchestrator::CalibrationBatchPlan
CalibrationOrchestrator::BuildCalibrationBatchPlan(const QItemSelectionModel* selectionModel,
                                                   int activePollDeviceCount,
                                                   int calibrationDeviceCount,
                                                   const QVector<int>& excludedRows,
                                                   const std::function<bool(int)>& canCalibrateRow) const
{
    CalibrationBatchPlan plan;
    if (!calibrationTableValid_)
        return plan;

    QVector<int> selectedRowsRaw;
    QVector<int> selectedRowsEligible;
    if (selectionModel != nullptr)
    {
        const auto selected = selectionModel->selectedRows();
        for (const QModelIndex& idx : selected)
        {
            const int row = idx.row();
            if (row < 0 || row >= calibrationDeviceCount)
                continue;
            if (!selectedRowsRaw.contains(row))
                selectedRowsRaw.append(row);
            if (canCalibrateRow && canCalibrateRow(row) && !selectedRowsEligible.contains(row))
                selectedRowsEligible.append(row);
        }
    }

    std::sort(selectedRowsRaw.begin(), selectedRowsRaw.end());
    std::sort(selectedRowsEligible.begin(), selectedRowsEligible.end());

    plan.useSelectedRowsMode = selectedRowsRaw.size() > 1;
    if (plan.useSelectedRowsMode)
    {
        plan.targetRows = selectedRowsEligible;
        plan.progressTotal = plan.targetRows.count();
    }
    else
    {
        for (int row = 0; row < activePollDeviceCount && row < calibrationDeviceCount; ++row)
        {
            if (canCalibrateRow && canCalibrateRow(row))
                plan.targetRows.append(row);
        }
        plan.progressTotal = plan.targetRows.count();
    }

    if (plan.ShouldStart())
    {
        plan.feedbackText = plan.useSelectedRowsMode
                                ? app::core::utf8::u8s(u8"Градуировка выбранных датчиков запущена...")
                                : app::core::utf8::u8s(u8"Градуировка диапазона запущена...");
    }
    return plan;
}

CalibrationOrchestrator::TemperatureCorrectionPlan
CalibrationOrchestrator::BuildTemperatureCorrectionPlan(int calibrationDeviceCount,
                                                        const QVector<int>& excludedRows) const
{
    TemperatureCorrectionPlan plan;
    int excludedInCalibrationRange = 0;
    for (int i = 0; i < calibrationDeviceCount; ++i)
    {
        if (excludedRows.contains(i))
            ++excludedInCalibrationRange;
    }

    plan.progressTotal = calibrationDeviceCount - excludedInCalibrationRange;
    if (plan.ShouldStart())
        plan.feedbackText = app::core::utf8::u8s(u8"Температурная правка запущена...");
    return plan;
}

std::vector<numeric::fixed> CalibrationOrchestrator::GasMixValuesForSensor(const app::core::Settings& settings,
                                                                           int sensorType) const
{
    if (sensorType == FLAG_CO_TYPE)
    {
        return {
            static_cast<numeric::fixed>(settings.Gas().carbonMonoxide.gasMix1),
            static_cast<numeric::fixed>(settings.Gas().carbonMonoxide.gasMix2)
        };
    }

    return {
        static_cast<numeric::fixed>(settings.Gas().methane.gasMix1),
        static_cast<numeric::fixed>(settings.Gas().methane.gasMix2),
        static_cast<numeric::fixed>(settings.Gas().methane.gasMix3)
    };
}

bool CalibrationOrchestrator::VerifyCarbonMonoxideTable(app::core::Settings& settings, QTableWidget* table) const
{
    if (table == nullptr)
        return false;

    table->blockSignals(true);
    bool ok = true;
    auto items = getTableItems<numeric::fixed>(table);

    static constexpr double mins[] = {CarbonMonoxideGasMix1Min, CarbonMonoxideGasMix2Min};
    static constexpr double maxs[] = {CarbonMonoxideGasMix1Max, CarbonMonoxideGasMix2Max};

    for (int i = 0; i < static_cast<int>(items.size()); ++i)
    {
        auto& current = items.at(i);
        auto& previous = items.at(i ? i - 1 : i);

        if (current.value < 0 || !current.ok || (i > 0 && current.value <= previous.value))
        {
            setItemColor(current.item, ::ui::theme::kError);
            if (i > 0)
                setItemColor(previous.item, ::ui::theme::kError);
            ok = false;
            break;
        }

        if (current.value < mins[i] || current.value > maxs[i])
            setItemColor(current.item, ::ui::theme::kWarning);
        else
            setItemColor(current.item, ::ui::theme::kNormal);
    }

    if (ok && items.size() >= 2)
    {
        settings.Gas().carbonMonoxide.gasMix1 = items.at(0).value;
        settings.Gas().carbonMonoxide.gasMix2 = items.at(1).value;
    }
    table->blockSignals(false);
    return ok;
}

bool CalibrationOrchestrator::VerifyMethaneTable(app::core::Settings& settings, QTableWidget* table) const
{
    if (table == nullptr)
        return false;

    table->blockSignals(true);
    bool ok = true;
    auto items = getTableItems<numeric::fixed>(table);

    static constexpr double mins[] = {MethaneGasMix1Min, MethaneGasMix2Min, MethaneGasMix3Min};
    static constexpr double maxs[] = {MethaneGasMix1Max, MethaneGasMix2Max, MethaneGasMix3Max};

    for (int i = 0; i < static_cast<int>(items.size()); ++i)
    {
        auto& current = items.at(i);
        auto& previous = items.at(i ? i - 1 : i);

        if (current.value < 0 || !current.ok || (i > 0 && current.value <= previous.value))
        {
            setItemColor(current.item, ::ui::theme::kError);
            if (i > 0)
                setItemColor(previous.item, ::ui::theme::kError);
            ok = false;
            break;
        }

        if (current.value < mins[i] || current.value > maxs[i])
            setItemColor(current.item, ::ui::theme::kWarning);
        else
            setItemColor(current.item, ::ui::theme::kNormal);
    }

    if (ok && items.size() >= 3)
    {
        settings.Gas().methane.gasMix1 = items.at(0).value;
        settings.Gas().methane.gasMix2 = items.at(1).value;
        settings.Gas().methane.gasMix3 = items.at(2).value;
    }
    table->blockSignals(false);
    return ok;
}
} // namespace app::orchestration
