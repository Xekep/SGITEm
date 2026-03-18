#include "app/ui/windows/workmodetab.h"

#include "ui_mainwindow.h"

#include <QCoreApplication>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidget>

namespace app::ui::tabs
{
namespace
{
QString trWorkMode(const char* sourceText)
{
    return QCoreApplication::translate("WorkModeTab", sourceText);
}
} // namespace

WorkModeTab::WorkModeTab(Ui::MainWindow* ui)
    : ui_(ui)
{
}

void WorkModeTab::SetupLayout()
{
    if (ui_ == nullptr || ui_->workModeTab == nullptr || ui_->workModeTab->layout() != nullptr)
        return;

    auto* tabLayout = new QVBoxLayout(ui_->workModeTab);
    tabLayout->setContentsMargins(6, 6, 6, 6);
    tabLayout->setSpacing(4);

    auto* workGroup = new QGroupBox(trWorkMode("Рабочий режим"), ui_->workModeTab);
    auto* workGroupLayout = new QVBoxLayout(workGroup);
    workGroupLayout->setContentsMargins(6, 6, 6, 6);
    workGroupLayout->setSpacing(4);

    auto* topRow = new QWidget(workGroup);
    auto* topLayout = new QHBoxLayout(topRow);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(6);

    if (ui_->workRangeHintLabel != nullptr)
    {
        ui_->workRangeHintLabel->setText(
            trWorkMode("Диапазон опроса задаётся в верхней панели. Двойной клик по строке открывает график, ПКМ показывает действия."));
        ui_->workRangeHintLabel->setWordWrap(true);
        ui_->workRangeHintLabel->setStyleSheet("color: #667085;");
    }

    topLayout->addWidget(ui_->workToolbarContainer, 1);

    if (helperLabel_ == nullptr)
    {
        helperLabel_ = new QLabel(trWorkMode("Двойной клик — график  •  ПКМ — действия"), topRow);
        helperLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        helperLabel_->setStyleSheet("color: #667085;");
        helperLabel_->setToolTip(trWorkMode("Подсказка по быстрым действиям в таблице рабочего режима"));
    }
    topLayout->addWidget(helperLabel_, 0, Qt::AlignRight | Qt::AlignVCenter);

    workGroupLayout->addWidget(topRow, 0);
    workGroupLayout->addWidget(ui_->workModeTableWidget, 1);
    tabLayout->addWidget(workGroup, 1);
}

std::optional<int> WorkModeTab::ResolveContextMenuRow(const QPoint& pos, int maxDeviceCount) const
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

QTableWidget* WorkModeTab::Table() const
{
    return ui_ == nullptr ? nullptr : ui_->workModeTableWidget;
}
} // namespace app::ui::tabs
