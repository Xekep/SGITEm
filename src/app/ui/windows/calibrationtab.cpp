#include "app/ui/windows/calibrationtab.h"

#include "app/ui/delegates/localizeddecimalitemdelegate.h"
#include "app/core/localenumeric.h"
#include "app/ui/theme.h"
#include "ui_mainwindow.h"

#include <QFont>
#include <QGroupBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLayoutItem>
#include <QItemSelectionModel>
#include <QMouseEvent>
#include <QRadioButton>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include "app/core/utf8text.h"

namespace app::ui::tabs
{
namespace
{
using Calibration = app::orchestration::CalibrationOrchestrator;

QTableWidgetItem& gasMixItem(QTableWidget& table, int column)
{
    auto* item = table.item(0, column);
    if (item == nullptr)
    {
        item = new QTableWidgetItem;
        table.setItem(0, column, item);
    }
    return *item;
}

std::optional<double> gasMixValue(const QTableWidget& table, int column)
{
    double value = 0;
    const auto* item = table.item(0, column);
    if (item && app::core::localenumeric::tryParseDouble(item->text(), &value))
        return value;
    return std::nullopt;
}

QColor cellColor(Calibration::CellStatus status)
{
    switch (status)
    {
    case Calibration::CellStatus::Warning: return ::ui::theme::kWarning;
    case Calibration::CellStatus::Error: return ::ui::theme::kError;
    case Calibration::CellStatus::Normal: return ::ui::theme::kNormal;
    }
    return ::ui::theme::kNormal;
}
} // namespace

CalibrationTab::CalibrationTab(Ui::MainWindow* ui)
    : ui_(ui)
{
}

void CalibrationTab::SetupLayout()
{
    if (ui_ == nullptr || ui_->calibrationTab == nullptr || ui_->calibrationTab->layout() != nullptr)
        return;

    auto* tabLayout = new QVBoxLayout(ui_->calibrationTab);
    tabLayout->setContentsMargins(6, 6, 6, 6);
    tabLayout->setSpacing(4);

    auto* calibGroup = new QGroupBox(QString(), ui_->calibrationTab);
    auto* calibGroupLayout = new QVBoxLayout(calibGroup);
    calibGroupLayout->setContentsMargins(6, 6, 6, 6);
    calibGroupLayout->setSpacing(4);

    auto* topRow = new QWidget(calibGroup);
    auto* topLayout = new QHBoxLayout(topRow);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(0);

    auto* pgsPanel = new QWidget(topRow);
    auto* pgsLayout = new QHBoxLayout(pgsPanel);
    pgsLayout->setContentsMargins(0, 0, 0, 0);
    pgsLayout->setSpacing(0);
    ui_->calibrationPgsLabel->setVisible(false);
    pgsLayout->addWidget(ui_->calibrationPgsSelectorContainer, 0, Qt::AlignVCenter);
    if (ui_->gasMixButtonsLayout != nullptr)
    {
        for (int i = ui_->gasMixButtonsLayout->count() - 1; i >= 0; --i)
        {
            QLayoutItem* item = ui_->gasMixButtonsLayout->itemAt(i);
            if (item != nullptr && item->spacerItem() != nullptr)
            {
                item = ui_->gasMixButtonsLayout->takeAt(i);
                delete item;
            }
        }
        ui_->gasMixButtonsLayout->setSpacing(3);
    }

    ui_->setGasMix1RadioButton->setText(app::core::utf8::u8s(u8"ПГС 1"));
    ui_->setGasMix2RadioButton->setText(app::core::utf8::u8s(u8"ПГС 2"));
    ui_->setGasMix3RadioButton->setText(app::core::utf8::u8s(u8"ПГС 3"));
    ui_->setGasMix1RadioButton->setToolTip(QString());
    ui_->setGasMix2RadioButton->setToolTip(QString());
    ui_->setGasMix3RadioButton->setToolTip(QString());
    ui_->setGasMix1RadioButton->setStatusTip(QString());
    ui_->setGasMix2RadioButton->setStatusTip(QString());
    ui_->setGasMix3RadioButton->setStatusTip(QString());
    ui_->setGasMix1RadioButton->setWhatsThis(QString());
    ui_->setGasMix2RadioButton->setWhatsThis(QString());
    ui_->setGasMix3RadioButton->setWhatsThis(QString());
    const QString pgsButtonStyle =
        "QRadioButton { padding: 2px 6px; border: 1px solid #9A9A9A; background: #F3F3F3; border-radius: 3px; }"
        "QRadioButton:hover { background: #FFFFFF; }"
        "QRadioButton:checked { background: #D9E9FF; border-color: #4B7BB7; font-weight: 700; }"
        "QRadioButton::indicator { width: 0px; height: 0px; }";
    ui_->setGasMix1RadioButton->setStyleSheet(pgsButtonStyle);
    ui_->setGasMix2RadioButton->setStyleSheet(pgsButtonStyle);
    ui_->setGasMix3RadioButton->setStyleSheet(pgsButtonStyle);
    ui_->setGasMix1RadioButton->setMinimumWidth(52);
    ui_->setGasMix2RadioButton->setMinimumWidth(52);
    ui_->setGasMix3RadioButton->setMinimumWidth(52);

    pgsLayout->addSpacing(14);
    pgsLayout->addStretch(1);
    pgsLayout->addWidget(ui_->calibrateSelectedButton, 0, Qt::AlignVCenter);
    ui_->calibrateSelectedButton->setMinimumWidth(0);
    ui_->calibrateSelectedButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    topLayout->addWidget(pgsPanel, 1);
    calibGroupLayout->addWidget(topRow, 0);

    auto* dataRow = new QWidget(calibGroup);
    auto* dataLayout = new QHBoxLayout(dataRow);
    dataLayout->setContentsMargins(0, 0, 0, 0);
    dataLayout->setSpacing(6);
    dataLayout->addWidget(ui_->calibrationTableWidget, 1);
    calibGroupLayout->addWidget(dataRow, 1);

    auto* mixRow = new QWidget(calibGroup);
    auto* mixLayout = new QHBoxLayout(mixRow);
    mixLayout->setContentsMargins(0, 0, 0, 0);
    mixLayout->setSpacing(6);

    auto configurePgsTableLayout = [](QGroupBox* group, QTableWidget* table) {
        if (group == nullptr || table == nullptr)
            return;

        table->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->setItemDelegate(new app::ui::delegates::LocalizedDecimalItemDelegate(table));

        if (group->layout() == nullptr)
        {
            auto* groupLayout = new QVBoxLayout(group);
            groupLayout->setContentsMargins(8, 8, 8, 8);
            groupLayout->setSpacing(0);
            groupLayout->addWidget(table, 1);
        }
    };
    configurePgsTableLayout(ui_->methanePgsGroupBox, ui_->methaneTableWidget);
    configurePgsTableLayout(ui_->carbonMonoxidePgsGroupBox, ui_->carbonMonoxideTableWidget);

    const int bottomGroupMinHeight = 92;
    ui_->methanePgsGroupBox->setMinimumHeight(bottomGroupMinHeight);
    ui_->carbonMonoxidePgsGroupBox->setMinimumHeight(bottomGroupMinHeight);
    ui_->calibrationInfoGroupBox->setMinimumHeight(bottomGroupMinHeight);
    ui_->methanePgsGroupBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    ui_->carbonMonoxidePgsGroupBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    ui_->calibrationInfoGroupBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    mixLayout->addWidget(ui_->methanePgsGroupBox, 2);
    mixLayout->addWidget(ui_->carbonMonoxidePgsGroupBox, 2);
    mixLayout->addWidget(ui_->calibrationInfoGroupBox, 1);

    if (ui_->tempCorrButton != nullptr)
        ui_->tempCorrButton->setText(app::core::utf8::u8s(u8"Темп. правка"));

    calibGroupLayout->addWidget(mixRow, 0);
    tabLayout->addWidget(calibGroup, 1);
}

std::optional<int> CalibrationTab::ResolveContextMenuRow(const QPoint& pos, int maxDeviceCount) const
{
    auto* table = Table();
    if (table == nullptr)
        return std::nullopt;

    int row = table->rowAt(pos.y());
    if (row < 0)
    {
        auto* item = table->itemAt(pos);
        if (item == nullptr)
            return std::nullopt;
        row = item->row();
    }

    if (row < 0 || row >= maxDeviceCount)
        return std::nullopt;

    return row;
}

QTableWidget* CalibrationTab::Table() const
{
    return ui_ == nullptr ? nullptr : ui_->calibrationTableWidget;
}

QVector<int> CalibrationTab::SelectedRows() const
{
    QVector<int> rows;
    const auto* table = Table();
    if (table && table->selectionModel())
    {
        for (const auto& index : table->selectionModel()->selectedRows())
            rows.append(index.row());
    }
    return rows;
}

int CalibrationTab::SelectedGasMix() const
{
    if (ui_ && ui_->setGasMix3RadioButton->isChecked()) return 2;
    if (ui_ && ui_->setGasMix2RadioButton->isChecked()) return 1;
    if (ui_ && ui_->setGasMix1RadioButton->isChecked()) return 0;
    return -1;
}

void CalibrationTab::SetGasMixTableValues(const app::core::Settings::GasSettings& gas)
{
    if (!ui_)
        return;
    auto& methane = *ui_->methaneTableWidget;
    auto& co = *ui_->carbonMonoxideTableWidget;
    const QSignalBlocker methaneSignals(&methane);
    const QSignalBlocker coSignals(&co);
    gasMixItem(methane, 0).setText(app::core::localenumeric::formatDouble(gas.methane.gasMix1));
    gasMixItem(methane, 1).setText(app::core::localenumeric::formatDouble(gas.methane.gasMix2));
    gasMixItem(methane, 2).setText(app::core::localenumeric::formatDouble(gas.methane.gasMix3));
    gasMixItem(co, 0).setText(app::core::localenumeric::formatDouble(gas.carbonMonoxide.gasMix1));
    gasMixItem(co, 1).setText(app::core::localenumeric::formatDouble(gas.carbonMonoxide.gasMix2));
}

Calibration::GasMixInput CalibrationTab::ReadGasMixes() const
{
    if (!ui_)
        return {};
    const auto& methane = *ui_->methaneTableWidget;
    const auto& co = *ui_->carbonMonoxideTableWidget;
    return {{gasMixValue(methane, 0), gasMixValue(methane, 1), gasMixValue(methane, 2)},
            {gasMixValue(co, 0), gasMixValue(co, 1)}};
}

void CalibrationTab::ShowGasMixValidation(const Calibration::GasMixValidation& validation)
{
    if (!ui_)
        return;
    const auto showCells = [](QTableWidget& table, const auto& cells) {
        const QSignalBlocker blockSignals(&table);
        for (int column = 0; column < static_cast<int>(cells.size()); ++column)
            gasMixItem(table, column).setBackground(cellColor(cells[static_cast<std::size_t>(column)]));
    };
    showCells(*ui_->methaneTableWidget, validation.methane);
    showCells(*ui_->carbonMonoxideTableWidget, validation.carbonMonoxide);
}

void CalibrationTab::ApplyActionState(const Calibration::ActionState& state)
{
    if (!ui_)
        return;

    ui_->tempCorrButton->setEnabled(state.temperatureCorrectionEnabled);
    auto* button = ui_->calibrateSelectedButton;
    const auto prefix = state.useSelectedRows ? app::core::utf8::u8s(u8"Градуировать выбранные ")
                                              : app::core::utf8::u8s(u8"Градуировать опрашиваемые ");
    const auto gasMix = app::core::utf8::u8s(u8"ПГС %1").arg(state.gasMix + 1);
    button->setText(prefix + gasMix);
    button->setRichText(prefix.toHtmlEscaped() + QStringLiteral("<b>%1</b>").arg(gasMix.toHtmlEscaped()));
    button->setEnabled(state.calibrationEnabled);
    if (!state.tablesValid)
        button->setToolTip(app::core::utf8::u8s(u8"Проверьте значения ПГС в таблицах: есть ошибки ввода."));
    else if (!state.temperatureCorrectionEnabled)
        button->setToolTip(app::core::utf8::u8s(u8"Нет опрашиваемых датчиков для градуировки."));
    else
        button->setToolTip(prefix + gasMix);
}
bool CalibrationTab::HandleHeaderCtrlSelection(QObject* watched, QEvent* event, int activeDeviceCount)
{
    auto* table = Table();
    if (table == nullptr || event == nullptr)
        return false;

    auto* header = table->verticalHeader();
    if (header == nullptr || watched != header->viewport())
        return false;

    auto* selectionModel = table->selectionModel();
    if (selectionModel == nullptr || table->model() == nullptr)
        return false;

    auto rowAtOrNearest = [header, activeDeviceCount](const QPoint& pos) {
        if (header == nullptr || header->viewport() == nullptr)
            return -1;

        const int width = std::max(1, header->viewport()->width());
        const int height = std::max(1, header->viewport()->height());
        const QPoint probe(width / 2, std::clamp(pos.y(), 0, height - 1));
        const int row = header->logicalIndexAt(probe);
        return (row >= 0 && row < activeDeviceCount) ? row : -1;
    };

    auto applyRange = [this, table, selectionModel](int currentRow) {
        const int previousStart = std::min(calibrationHeaderCtrlStartRow_, calibrationHeaderCtrlEndRow_);
        const int previousEnd = std::max(calibrationHeaderCtrlStartRow_, calibrationHeaderCtrlEndRow_);
        const int currentStart = std::min(calibrationHeaderCtrlStartRow_, currentRow);
        const int currentEnd = std::max(calibrationHeaderCtrlStartRow_, currentRow);
        const int unionStart = std::min(previousStart, currentStart);
        const int unionEnd = std::max(previousEnd, currentEnd);

        for (int targetRow = unionStart; targetRow <= unionEnd; ++targetRow)
        {
            if (!calibrationHeaderCtrlOriginalSelection_.contains(targetRow))
                calibrationHeaderCtrlOriginalSelection_.emplace(
                    targetRow,
                    selectionModel->isRowSelected(targetRow, QModelIndex()));

            const bool inCurrentRange = (targetRow >= currentStart && targetRow <= currentEnd);
            const bool shouldSelect = inCurrentRange
                ? calibrationHeaderCtrlSelectRange_
                : calibrationHeaderCtrlOriginalSelection_.at(targetRow);

            const QModelIndex targetIndex = table->model()->index(targetRow, 0);
            if (!targetIndex.isValid())
                continue;

            selectionModel->select(
                targetIndex,
                (shouldSelect ? QItemSelectionModel::Select : QItemSelectionModel::Deselect) |
                    QItemSelectionModel::Rows);
        }

        calibrationHeaderCtrlEndRow_ = currentRow;
        calibrationHeaderCtrlAppliedRange_ = calibrationHeaderCtrlAppliedRange_ ||
                                            (currentRow != calibrationHeaderCtrlStartRow_);
    };

    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick)
    {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (mouseEvent->button() != Qt::LeftButton || !(mouseEvent->modifiers() & Qt::ControlModifier))
            return false;

        const int row = header->logicalIndexAt(mouseEvent->position().toPoint());
        if (row < 0 || row >= activeDeviceCount)
            return false;

        calibrationHeaderCtrlSelectionActive_ = true;
        calibrationHeaderCtrlStartRow_ = row;
        calibrationHeaderCtrlEndRow_ = row;
        calibrationHeaderCtrlAppliedRange_ = false;
        calibrationHeaderCtrlOriginalSelection_.clear();
        const bool originallySelected = selectionModel->isRowSelected(row, QModelIndex());
        calibrationHeaderCtrlOriginalSelection_.emplace(row, originallySelected);
        calibrationHeaderCtrlSelectRange_ = !originallySelected;
        if (header->viewport() != nullptr)
            header->viewport()->grabMouse();

        if (calibrationHeaderCtrlSelectRange_)
        {
            const QModelIndex rowIndex = table->model()->index(row, 0);
            if (rowIndex.isValid())
            {
                selectionModel->select(rowIndex, QItemSelectionModel::Select | QItemSelectionModel::Rows);
            }
        }
        return true;
    }

    if (event->type() == QEvent::MouseMove)
    {
        if (!calibrationHeaderCtrlSelectionActive_)
            return false;

        auto* moveEvent = static_cast<QMouseEvent*>(event);
        if (!(moveEvent->buttons() & Qt::LeftButton))
            return true;

        const int row = rowAtOrNearest(moveEvent->position().toPoint());
        if (row >= 0 && row < activeDeviceCount)
            applyRange(row);
        return true;
    }

    if (event->type() == QEvent::MouseButtonRelease)
    {
        if (!calibrationHeaderCtrlSelectionActive_)
            return false;

        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        const int row = rowAtOrNearest(mouseEvent->position().toPoint());
        if (row >= 0 && row < activeDeviceCount)
            applyRange(row);

        if (!calibrationHeaderCtrlAppliedRange_)
        {
            const QModelIndex rowIndex = table->model()->index(calibrationHeaderCtrlStartRow_, 0);
            if (rowIndex.isValid())
            {
                selectionModel->select(
                    rowIndex,
                    (calibrationHeaderCtrlSelectRange_ ? QItemSelectionModel::Select
                                                      : QItemSelectionModel::Deselect) |
                        QItemSelectionModel::Rows);
            }
        }


        calibrationHeaderCtrlSelectionActive_ = false;
        calibrationHeaderCtrlStartRow_ = -1;
        calibrationHeaderCtrlEndRow_ = -1;
        calibrationHeaderCtrlAppliedRange_ = false;
        calibrationHeaderCtrlSelectRange_ = true;
        calibrationHeaderCtrlOriginalSelection_.clear();
        if (header->viewport() != nullptr && header->viewport()->mouseGrabber() == header->viewport())
            header->viewport()->releaseMouse();
        return true;
    }

    return false;
}

} // namespace app::ui::tabs
