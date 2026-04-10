#include "app/ui/windows/calibrationtab.h"

#include "app/ui/delegates/localizeddecimalitemdelegate.h"
#include "ui_mainwindow.h"

#include <QFont>
#include <QGroupBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLayoutItem>
#include <QRadioButton>
#include <QSizePolicy>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidget>
#include "app/core/utf8text.h"

namespace app::ui::tabs
{
namespace
{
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
} // namespace app::ui::tabs
