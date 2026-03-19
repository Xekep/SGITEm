#include "app/ui/windows/calibrationtab.h"

#include "ui_mainwindow.h"

#include <QCoreApplication>
#include <QFont>
#include <QGroupBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayoutItem>
#include <QRadioButton>
#include <QSizePolicy>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidget>

namespace app::ui::tabs
{
namespace
{
QString trCalibration(const char* sourceText)
{
    return QCoreApplication::translate("CalibrationTab", sourceText);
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
    topLayout->setSpacing(6);
    if (ui_->calibRangeHintLabel != nullptr)
    {
        ui_->calibRangeHintLabel->setText(
            trCalibration("Диапазон опроса задаётся в верхней панели. Выберите ПГС и запустите операцию для опрашиваемых или выделенных датчиков."));
        ui_->calibRangeHintLabel->setWordWrap(true);
        ui_->calibRangeHintLabel->setStyleSheet("color: #667085;");
    }
    topLayout->addWidget(ui_->calibrationToolbarContainer, 1);

    auto* pgsPanel = new QWidget(topRow);
    auto* pgsLayout = new QHBoxLayout(pgsPanel);
    pgsLayout->setContentsMargins(0, 0, 0, 0);
    pgsLayout->setSpacing(6);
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
        ui_->gasMixButtonsLayout->setSpacing(4);
    }

    ui_->setGasMix1RadioButton->setText(trCalibration("ПГС 1"));
    ui_->setGasMix2RadioButton->setText(trCalibration("ПГС 2"));
    ui_->setGasMix3RadioButton->setText(trCalibration("ПГС 3"));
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
        "QRadioButton { padding: 3px 8px; border: 1px solid #9A9A9A; background: #F3F3F3; border-radius: 3px; }"
        "QRadioButton:hover { background: #FFFFFF; }"
        "QRadioButton:checked { background: #D9E9FF; border-color: #4B7BB7; font-weight: 700; }"
        "QRadioButton::indicator { width: 0px; height: 0px; }";
    ui_->setGasMix1RadioButton->setStyleSheet(pgsButtonStyle);
    ui_->setGasMix2RadioButton->setStyleSheet(pgsButtonStyle);
    ui_->setGasMix3RadioButton->setStyleSheet(pgsButtonStyle);
    ui_->setGasMix1RadioButton->setMinimumWidth(58);
    ui_->setGasMix2RadioButton->setMinimumWidth(58);
    ui_->setGasMix3RadioButton->setMinimumWidth(58);

    currentGasMixLabel_ = new QLabel(trCalibration("Текущий ПГС: ПГС 1"), pgsPanel);
    currentGasMixLabel_->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
    QFont currentGasMixFont = currentGasMixLabel_->font();
    currentGasMixFont.setBold(true);
    currentGasMixLabel_->setFont(currentGasMixFont);
    pgsLayout->addWidget(currentGasMixLabel_, 0, Qt::AlignVCenter);

    actionFeedbackLabel_ = new QLabel(pgsPanel);
    actionFeedbackLabel_->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
    actionFeedbackLabel_->setMinimumWidth(210);
    actionFeedbackLabel_->setWordWrap(true);
    actionFeedbackLabel_->setStyleSheet("color: #667085;");
    actionFeedbackLabel_->hide();
    pgsLayout->addWidget(actionFeedbackLabel_, 1, Qt::AlignVCenter);

    pgsLayout->addWidget(ui_->calibrateSelectedButton, 0, Qt::AlignVCenter);
    topLayout->addWidget(pgsPanel, 0);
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
        ui_->tempCorrButton->setText(trCalibration("Темп. правка"));

    calibGroupLayout->addWidget(mixRow, 0);
    tabLayout->addWidget(calibGroup, 1);
}

void CalibrationTab::SetActionFeedback(const QString& text, FeedbackTone tone)
{
    if (actionFeedbackLabel_ == nullptr)
        return;

    if (text.trimmed().isEmpty())
    {
        actionFeedbackLabel_->clear();
        actionFeedbackLabel_->setToolTip(QString());
        actionFeedbackLabel_->hide();
        return;
    }

    QString color = "#667085";
    if (tone == FeedbackTone::Success)
        color = "#067647";
    else if (tone == FeedbackTone::Error)
        color = "#B42318";

    actionFeedbackLabel_->setStyleSheet(QString("color: %1;").arg(color));
    actionFeedbackLabel_->setText(text);
    actionFeedbackLabel_->setToolTip(text);
    actionFeedbackLabel_->show();
}

void CalibrationTab::ClearActionFeedback()
{
    SetActionFeedback(QString(), FeedbackTone::Info);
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

QLabel* CalibrationTab::CurrentGasMixLabel() const
{
    return currentGasMixLabel_;
}
} // namespace app::ui::tabs

