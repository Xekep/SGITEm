#include "app/ui/windows/primarysettingstab.h"

#include "app/core/localenumeric.h"
#include "app/ui/delegates/localizeddecimalitemdelegate.h"
#include "app/ui/theme.h"
#include "ui_mainwindow.h"

#include <QAbstractItemView>
#include <QBrush>
#include <QComboBox>
#include <QEvent>
#include <QFont>
#include <QGroupBox>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLayout>
#include <QMouseEvent>
#include <QPalette>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include "app/core/utf8text.h"

namespace app::ui::tabs
{
namespace
{
QString buildPrimaryTableStyle(const QColor& borderColor)
{
    return QString(
               "QTableWidget {"
               " selection-background-color: transparent;"
               " selection-color: palette(text);"
               " border: 2px solid %1;"
               " border-radius: 6px;"
               "}"
               "QTableWidget::item:selected:active { background: transparent; color: palette(text); }"
               "QTableWidget::item:selected:!active { background: transparent; color: palette(text); }")
        .arg(borderColor.name(QColor::HexArgb));
}

QString buildFeedbackFrameStyle(const QColor& borderColor)
{
    return QStringLiteral(
               "QWidget#primaryFeedbackFrame {"
               " background: transparent;"
               " border: 2px solid %1;"
               " border-radius: 6px;"
               "}")
        .arg(borderColor.name(QColor::HexArgb));
}

enum class UiDeviceClass : int
{
    Domestic = 0,
    Industrial = 1
};

enum class UiSensorType : int
{
    CH4 = 0,
    CO = 1
};

enum class UiValveMode : int
{
    WithValve = 0,
    WithoutValve = 1
};

UiDeviceClass deviceClassFromCombo(const QComboBox* combo)
{
    if (combo == nullptr)
        return UiDeviceClass::Domestic;
    return static_cast<UiDeviceClass>(combo->currentData().toInt());
}

UiSensorType sensorTypeFromCombo(const QComboBox* combo)
{
    if (combo == nullptr)
        return UiSensorType::CH4;
    return static_cast<UiSensorType>(combo->currentData().toInt());
}

UiValveMode valveModeFromCombo(const QComboBox* combo)
{
    if (combo == nullptr)
        return UiValveMode::WithValve;
    return static_cast<UiValveMode>(combo->currentData().toInt());
}

QString toLabel(UiDeviceClass value)
{
    return value == UiDeviceClass::Industrial ? app::core::utf8::u8s(u8"Промышленный") : app::core::utf8::u8s(u8"Бытовой");
}

QString toLabel(UiSensorType value)
{
    return value == UiSensorType::CO ? "CO" : "CH4";
}

QString toLabel(UiValveMode value)
{
    return value == UiValveMode::WithoutValve ? app::core::utf8::u8s(u8"Без клапана") : app::core::utf8::u8s(u8"С клапаном");
}

constexpr int kPrimaryRowVersion = 0;
constexpr int kPrimaryRowAddress = 1;
constexpr int kPrimaryRowSerial = 2;
constexpr int kPrimaryRowThreshold1 = 3;
constexpr int kPrimaryRowThreshold2 = 4;
constexpr int kPrimaryRowOverload = 5;
constexpr int kPrimaryRowDeviceClass = 6;
constexpr int kPrimaryRowSensorType = 7;
constexpr int kPrimaryRowValveMode = 8;
constexpr int kPrimaryRowTempThreshold1 = 9;
constexpr int kPrimaryRowTempThreshold2 = 10;
constexpr int kPrimaryRowTCompTemp1 = 11;
constexpr int kPrimaryRowTCompTemp2 = 12;
constexpr int kPrimaryRowTCompTemp3 = 13;
constexpr int kPrimaryRowTCompCoeff1 = 14;
constexpr int kPrimaryRowTCompCoeff2 = 15;
constexpr int kPrimaryRowTCompCoeff3 = 16;
constexpr int kPrimaryRowTCompCoeff4 = 17;
constexpr int kPrimaryRowCount = 18;
constexpr int kDefaultTCompTemp1 = 13;
constexpr int kDefaultTCompTemp2 = 27;
constexpr int kDefaultTCompTemp3 = 40;
constexpr double kDefaultTCompCoeff1 = 1.0;
constexpr double kDefaultTCompCoeff2 = 0.915;
constexpr double kDefaultTCompCoeff3 = 0.9;
constexpr double kDefaultTCompCoeff4 = 1.075;

const QStringList& readOverlayFrames()
{
    static const QStringList kFrames = {
        app::core::utf8::u8s(u8"Чтение настроек"),
        app::core::utf8::u8s(u8"Чтение настроек."),
        app::core::utf8::u8s(u8"Чтение настроек.."),
        app::core::utf8::u8s(u8"Чтение настроек...")
    };
    return kFrames;
}

bool isReadErrorMessage(const QString& text)
{
    return text.trimmed() == app::core::utf8::u8s(u8"Ошибка чтения");
}
} // namespace

PrimarySettingsTab::PrimarySettingsTab(Ui::MainWindow* ui)
    : ui_(ui)
{
}

void PrimarySettingsTab::SetupLayout(QObject* eventFilterTarget, const Callbacks& callbacks)
{
    callbacks_ = callbacks;
    if (ui_ == nullptr || ui_->primarySettingsTab == nullptr || ui_->primarySettingsTab->layout() != nullptr)
        return;

    BuildUnifiedTable(eventFilterTarget);

    auto* tabLayout = new QVBoxLayout(ui_->primarySettingsTab);
    tabLayout->setContentsMargins(6, 6, 6, 6);
    tabLayout->setSpacing(4);

    auto* primaryGroup = new QGroupBox(QString(), ui_->primarySettingsTab);
    auto* primaryGroupLayout = new QVBoxLayout(primaryGroup);
    primaryGroupLayout->setContentsMargins(6, 6, 6, 6);
    primaryGroupLayout->setSpacing(4);

    auto* topRowWidget = new QWidget(primaryGroup);
    auto* topRowLayout = new QHBoxLayout(topRowWidget);
    topRowLayout->setContentsMargins(0, 0, 0, 0);
    topRowLayout->setSpacing(6);

    topRowLayout->addWidget(ui_->primaryAddressRowContainer, 1);
    primaryGroupLayout->addWidget(topRowWidget, 0);
    primaryGroupLayout->addWidget(table_, 1);
    primaryGroupLayout->addWidget(ui_->primaryResetOptionsContainer, 0);

    tabLayout->addWidget(primaryGroup, 1);
    tabLayout->addWidget(ui_->primaryActionButtonsContainer, 0);

    ui_->primaryActionButtonsContainer->setMinimumHeight(0);
    ui_->readSettingsButton->setMinimumHeight(0);
    ui_->writeSettingsButton->setMinimumHeight(0);
    ui_->defaultSensorResourceButton->setMinimumHeight(0);
    ui_->horizontalLayout_4->setContentsMargins(0, 0, 0, 0);
    ui_->horizontalLayout_4->setSpacing(4);
    if (ui_->primaryAddressHintLabel != nullptr)
    {
        ui_->primaryAddressHintLabel->setText(
            app::core::utf8::u8s(u8"Адрес датчика задаётся в верхней панели. Сначала прочитайте настройки, затем редактируйте и записывайте изменения."));
        ui_->primaryAddressHintLabel->setWordWrap(true);
        ui_->primaryAddressHintLabel->setStyleSheet("color: #667085;");

    }
    if (ui_->readSettingsButton != nullptr)
        ui_->readSettingsButton->setToolTip(QString());
    if (ui_->writeSettingsButton != nullptr)
        ui_->writeSettingsButton->setToolTip(QString());

    readButtonText_ = ui_->readSettingsButton == nullptr ? QString() : ui_->readSettingsButton->text();
}

void PrimarySettingsTab::EnsureDefaultSensorSelection()
{
    if (sensorCombo_ != nullptr && sensorCombo_->currentIndex() < 0)
        sensorCombo_->setCurrentIndex(0);
}

void PrimarySettingsTab::BuildUnifiedTable(QObject* eventFilterTarget)
{
    if (ui_ == nullptr)
        return;

    if (table_ == nullptr)
    {
        table_ = new QTableWidget(kPrimaryRowCount, 2, ui_->primarySettingsTab);
        table_->setObjectName("primarySettingsUnifiedTable");
    }
    if (table_->columnCount() != 2 || table_->rowCount() != kPrimaryRowCount)
    {
        table_->setRowCount(kPrimaryRowCount);
        table_->setColumnCount(2);
    }
    if (eventFilterTarget != nullptr)
    {
        table_->installEventFilter(eventFilterTarget);
        table_->viewport()->installEventFilter(eventFilterTarget);
    }
    if (table_->itemDelegateForColumn(1) == nullptr)
        table_->setItemDelegateForColumn(1, new app::ui::delegates::LocalizedDecimalItemDelegate(table_));
    ApplyBaseTableStyle();
    table_->setAlternatingRowColors(true);
    table_->verticalHeader()->setVisible(false);
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    table_->setColumnWidth(1, 190);
    table_->setEditTriggers(QAbstractItemView::AllEditTriggers);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setSelectionBehavior(QAbstractItemView::SelectItems);
    table_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    table_->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    table_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    table_->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    table_->verticalHeader()->setDefaultSectionSize(29);
    table_->setHorizontalHeaderLabels(QStringList() << app::core::utf8::u8s(u8"Параметр") << app::core::utf8::u8s(u8"Значение"));

    const QStringList labels = {
        app::core::utf8::u8s(u8"Версия ПО"),
        app::core::utf8::u8s(u8"Сетевой номер"),
        app::core::utf8::u8s(u8"Заводской номер (SN)"),
        app::core::utf8::u8s(u8"Порог 1"),
        app::core::utf8::u8s(u8"Порог 2"),
        app::core::utf8::u8s(u8"Перегрузка"),
        app::core::utf8::u8s(u8"Класс прибора"),
        app::core::utf8::u8s(u8"Тип прибора"),
        app::core::utf8::u8s(u8"Работа с клапаном"),
        app::core::utf8::u8s(u8"Темп. порог 1"),
        app::core::utf8::u8s(u8"Темп. порог 2"),
        app::core::utf8::u8s(u8"ТК темп. 1"),
        app::core::utf8::u8s(u8"ТК темп. 2"),
        app::core::utf8::u8s(u8"ТК темп. 3"),
        app::core::utf8::u8s(u8"ТК коэфф. 1"),
        app::core::utf8::u8s(u8"ТК коэфф. 2"),
        app::core::utf8::u8s(u8"ТК коэфф. 3"),
        app::core::utf8::u8s(u8"ТК коэфф. 4")
    };

    for (int row = 0; row < labels.size(); ++row)
    {
        auto* nameItem = new QTableWidgetItem(labels[row]);
        nameItem->setFlags((nameItem->flags() | Qt::ItemIsEnabled) & ~Qt::ItemIsEditable);
        nameItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        table_->setItem(row, 0, nameItem);

        auto* valueItem = new QTableWidgetItem();
        valueItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        table_->setItem(row, 1, valueItem);
    }

    auto* versionNameItem = table_->item(kPrimaryRowVersion, 0);
    auto* versionValueItem = table_->item(kPrimaryRowVersion, 1);
    if (versionNameItem != nullptr)
    {
        versionNameItem->setForeground(QBrush(QColor(130, 130, 130)));
        versionNameItem->setFlags(versionNameItem->flags() & ~Qt::ItemIsSelectable);
    }
    if (versionValueItem != nullptr)
    {
        versionValueItem->setForeground(QBrush(QColor(130, 130, 130)));
        versionValueItem->setBackground(QBrush(QColor(240, 240, 240)));
        versionValueItem->setFlags(versionValueItem->flags() & ~(Qt::ItemIsEditable | Qt::ItemIsSelectable | Qt::ItemIsEnabled));
    }

    addrSpin_ = new QSpinBox(table_);
    addrSpin_->setRange(1, 247);
    addrSpin_->setButtonSymbols(QAbstractSpinBox::UpDownArrows);
    addrSpin_->setAlignment(Qt::AlignRight);
    addrSpin_->setFrame(false);
    addrSpin_->setKeyboardTracking(false);
    addrSpin_->setMinimumWidth(170);
    addrSpin_->setStyleSheet(QStringLiteral("QSpinBox::up-button, QSpinBox::down-button { width: 24px; }"));
    if (eventFilterTarget != nullptr)
        addrSpin_->installEventFilter(eventFilterTarget);
    table_->setCellWidget(kPrimaryRowAddress, 1, addrSpin_);
    addrSpinLastValue_ = addrSpin_->value();
    QObject::connect(addrSpin_, &QSpinBox::valueChanged, [this](int value) {
        if (syncInProgress_ || table_ == nullptr)
            return;

        const int delta = value - addrSpinLastValue_;
        addrSpinLastValue_ = value;
        if (!spinPairSyncInProgress_ &&
            addrSpinSyncArmed_ &&
            (delta == 1 || delta == -1) &&
            serialSpin_ != nullptr)
        {
            spinPairSyncInProgress_ = true;
            const int serialValue = serialSpin_->value();
            const int bounded = std::clamp(serialValue + delta, serialSpin_->minimum(), serialSpin_->maximum());
            serialSpin_->setValue(bounded);
            spinPairSyncInProgress_ = false;
        }

        auto* item = table_->item(kPrimaryRowAddress, 1);
        if (item != nullptr)
            item->setText(QString::number(value));
        SyncLegacyFromUnified(kPrimaryRowAddress);
        NotifySettingsChanged();
    });

    serialSpin_ = new QSpinBox(table_);
    serialSpin_->setRange(1, 65535);
    serialSpin_->setButtonSymbols(QAbstractSpinBox::UpDownArrows);
    serialSpin_->setAlignment(Qt::AlignRight);
    serialSpin_->setFrame(false);
    serialSpin_->setKeyboardTracking(false);
    serialSpin_->setMinimumWidth(170);
    serialSpin_->setStyleSheet(QStringLiteral("QSpinBox::up-button, QSpinBox::down-button { width: 24px; }"));
    if (eventFilterTarget != nullptr)
        serialSpin_->installEventFilter(eventFilterTarget);
    table_->setCellWidget(kPrimaryRowSerial, 1, serialSpin_);
    serialSpinLastValue_ = serialSpin_->value();
    QObject::connect(serialSpin_, &QSpinBox::valueChanged, [this](int value) {
        if (syncInProgress_ || table_ == nullptr)
            return;

        const int delta = value - serialSpinLastValue_;
        serialSpinLastValue_ = value;
        if (!spinPairSyncInProgress_ &&
            serialSpinSyncArmed_ &&
            (delta == 1 || delta == -1) &&
            addrSpin_ != nullptr)
        {
            spinPairSyncInProgress_ = true;
            const int addrValue = addrSpin_->value();
            const int bounded = std::clamp(addrValue + delta, addrSpin_->minimum(), addrSpin_->maximum());
            addrSpin_->setValue(bounded);
            spinPairSyncInProgress_ = false;
        }

        auto* item = table_->item(kPrimaryRowSerial, 1);
        if (item != nullptr)
            item->setText(QString::number(value));
        SyncLegacyFromUnified(kPrimaryRowSerial);
        NotifySettingsChanged();
    });

    classCombo_ = new QComboBox(table_);
    classCombo_->addItem(app::core::utf8::u8s(u8"Бытовой"), static_cast<int>(UiDeviceClass::Domestic));
    classCombo_->addItem(app::core::utf8::u8s(u8"Промышленный"), static_cast<int>(UiDeviceClass::Industrial));
    classCombo_->setMinimumWidth(170);
    table_->setCellWidget(kPrimaryRowDeviceClass, 1, classCombo_);
    QObject::connect(classCombo_, &QComboBox::currentIndexChanged, [this](int) {
        if (syncInProgress_)
            return;
        NotifySettingsChanged();
    });

    sensorCombo_ = new QComboBox(table_);
    sensorCombo_->addItem("CH4", static_cast<int>(UiSensorType::CH4));
    sensorCombo_->addItem("CO", static_cast<int>(UiSensorType::CO));
    sensorCombo_->setItemData(0, QBrush(::ui::theme::kSensorTypeCH4), Qt::BackgroundRole);
    sensorCombo_->setItemData(1, QBrush(::ui::theme::kSensorTypeCO), Qt::BackgroundRole);
    sensorCombo_->setMinimumWidth(170);
    table_->setCellWidget(kPrimaryRowSensorType, 1, sensorCombo_);
    QObject::connect(sensorCombo_, &QComboBox::currentIndexChanged, [this](int) {
        if (syncInProgress_)
            return;
        ApplySensorVisuals();
        NotifySensorTypeChanged();
    });

    valveCombo_ = new QComboBox(table_);
    valveCombo_->addItem(app::core::utf8::u8s(u8"С клапаном"), static_cast<int>(UiValveMode::WithValve));
    valveCombo_->addItem(app::core::utf8::u8s(u8"Без клапана"), static_cast<int>(UiValveMode::WithoutValve));
    valveCombo_->setMinimumWidth(170);
    table_->setCellWidget(kPrimaryRowValveMode, 1, valveCombo_);
    QObject::connect(valveCombo_, &QComboBox::currentIndexChanged, [this](int) {
        if (syncInProgress_)
            return;
        NotifySettingsChanged();
    });

    QObject::connect(table_, &QTableWidget::cellDoubleClicked, [this](int row, int column) {
        Q_UNUSED(column)
        if (table_ == nullptr || syncInProgress_ || table_->isRowHidden(row))
            return;

        auto cycleCombo = [](QComboBox* combo) {
            if (combo == nullptr || combo->count() < 2)
                return;
            combo->setCurrentIndex((combo->currentIndex() + 1) % combo->count());
        };

        if (row == kPrimaryRowDeviceClass)
            cycleCombo(classCombo_);
        else if (row == kPrimaryRowSensorType)
            cycleCombo(sensorCombo_);
        else if (row == kPrimaryRowValveMode)
            cycleCombo(valveCombo_);
        else if (row == kPrimaryRowThreshold1 || row == kPrimaryRowThreshold2 || row == kPrimaryRowOverload)
        {
            NotifySensorTypeChanged();
            SyncLegacyFromUnified(kPrimaryRowThreshold1);
            SyncLegacyFromUnified(kPrimaryRowThreshold2);
            SyncLegacyFromUnified(kPrimaryRowOverload);
            NotifyTempCompChanged();
        }
        else if (row >= kPrimaryRowTempThreshold1 && row <= kPrimaryRowTempThreshold2)
        {
            auto setPrimary = [this](int targetRow, const QString& value) {
                auto* item = table_->item(targetRow, 1);
                if (item != nullptr)
                    item->setText(value);
            };

            setPrimary(kPrimaryRowTempThreshold1, QString::number(40));
            setPrimary(kPrimaryRowTempThreshold2, QString::number(70));
            SyncLegacyFromUnified(kPrimaryRowTempThreshold1);
            SyncLegacyFromUnified(kPrimaryRowTempThreshold2);
            NotifyTempCompChanged();
        }
        else if (row >= kPrimaryRowTCompTemp1 && row <= kPrimaryRowTCompCoeff4)
        {
            auto setPrimary = [this](int targetRow, const QString& value) {
                auto* item = table_->item(targetRow, 1);
                if (item != nullptr)
                    item->setText(value);
            };

            setPrimary(kPrimaryRowTCompTemp1, QString::number(kDefaultTCompTemp1));
            setPrimary(kPrimaryRowTCompTemp2, QString::number(kDefaultTCompTemp2));
            setPrimary(kPrimaryRowTCompTemp3, QString::number(kDefaultTCompTemp3));
            setPrimary(kPrimaryRowTCompCoeff1, app::core::localenumeric::formatDouble(kDefaultTCompCoeff1, 'f', 3));
            setPrimary(kPrimaryRowTCompCoeff2, app::core::localenumeric::formatDouble(kDefaultTCompCoeff2, 'f', 3));
            setPrimary(kPrimaryRowTCompCoeff3, app::core::localenumeric::formatDouble(kDefaultTCompCoeff3, 'f', 3));
            setPrimary(kPrimaryRowTCompCoeff4, app::core::localenumeric::formatDouble(kDefaultTCompCoeff4, 'f', 3));

            SyncLegacyFromUnified(kPrimaryRowTCompTemp1);
            SyncLegacyFromUnified(kPrimaryRowTCompTemp2);
            SyncLegacyFromUnified(kPrimaryRowTCompTemp3);
            SyncLegacyFromUnified(kPrimaryRowTCompCoeff1);
            SyncLegacyFromUnified(kPrimaryRowTCompCoeff2);
            SyncLegacyFromUnified(kPrimaryRowTCompCoeff3);
            SyncLegacyFromUnified(kPrimaryRowTCompCoeff4);
            NotifyTempCompChanged();
        }
    });

    QObject::connect(table_, &QTableWidget::itemChanged, [this](QTableWidgetItem* item) {
        if (item == nullptr || syncInProgress_ || item->column() != 1)
            return;
        if (item->row() <= kPrimaryRowSerial)
            return;
        if (item->row() >= kPrimaryRowDeviceClass && item->row() <= kPrimaryRowValveMode)
            return;
        SyncLegacyFromUnified(item->row());
        if (item->row() >= kPrimaryRowTempThreshold1)
            NotifyTempCompChanged();
        else
            NotifySettingsChanged();
    });

    table_->setMinimumHeight(0);
    EnsureReadOverlay();
    EnsureFeedbackFrame();
}

void PrimarySettingsTab::EnsureReadOverlay()
{
    if (table_ == nullptr)
        return;

    auto* viewport = table_->viewport();
    if (viewport == nullptr)
        return;

    if (readOverlay_ == nullptr)
    {
        readOverlay_ = new QWidget(viewport);
        readOverlay_->setObjectName("primaryReadOverlay");
        readOverlay_->setStyleSheet("background-color: rgba(255, 255, 255, 196);");
        readOverlay_->setCursor(Qt::BusyCursor);

        auto* layout = new QVBoxLayout(readOverlay_);
        layout->setContentsMargins(12, 12, 12, 12);
        layout->addStretch(1);

        readOverlayLabel_ = new QLabel(readOverlay_);
        readOverlayLabel_->setAlignment(Qt::AlignCenter);
        QFont overlayFont = readOverlayLabel_->font();
        overlayFont.setBold(true);
        overlayFont.setPointSize(std::max(overlayFont.pointSize(), 11));
        readOverlayLabel_->setFont(overlayFont);
        ApplyReadOverlayLabelStyle(QColor(52, 64, 84), QColor(52, 64, 84, 48));
        readOverlayLabel_->setMinimumWidth(230);
        layout->addWidget(readOverlayLabel_, 0, Qt::AlignCenter);
        layout->addStretch(1);

        readOverlay_->hide();
    }

    if (readOverlayTimer_ == nullptr)
    {
        readOverlayTimer_ = new QTimer(viewport);
        readOverlayTimer_->setInterval(240);
        QObject::connect(readOverlayTimer_, &QTimer::timeout, [this]() {
            if (readOverlay_ == nullptr || !readOverlay_->isVisible())
                return;
            readOverlayFrame_ = (readOverlayFrame_ + 1) % 4;
            UpdateReadOverlayText();
        });
    }

    UpdateReadOverlayGeometry();
    UpdateReadOverlayText();
}

void PrimarySettingsTab::UpdateReadOverlayGeometry()
{
    if (readOverlay_ == nullptr || table_ == nullptr)
        return;

    if (auto* viewport = table_->viewport())
    {
        readOverlay_->setGeometry(viewport->rect());
        readOverlay_->raise();
    }
}

void PrimarySettingsTab::UpdateReadOverlayText()
{
    if (readOverlayLabel_ == nullptr)
        return;

    const QStringList& frames = readOverlayFrames();
    readOverlayLabel_->setText(frames.at(readOverlayFrame_ % frames.size()));
}

void PrimarySettingsTab::EnsureFeedbackFrame()
{
    if (table_ == nullptr)
        return;

    if (feedbackFrame_ == nullptr)
    {
        feedbackFrame_ = new QWidget(table_);
        feedbackFrame_->setObjectName("primaryFeedbackFrame");
        feedbackFrame_->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        feedbackFrame_->setStyleSheet(buildFeedbackFrameStyle(QColor(0, 0, 0, 0)));
        feedbackFrame_->hide();
    }

    UpdateFeedbackFrameGeometry();
}

void PrimarySettingsTab::SetReadInProgress(bool active)
{
    EnsureReadOverlay();
    readInProgress_ = active;

    if (ui_ != nullptr && ui_->readSettingsButton != nullptr)
    {
        if (readButtonText_.isEmpty())
            readButtonText_ = ui_->readSettingsButton->text();
        ui_->readSettingsButton->setEnabled(!active);
        ui_->readSettingsButton->setText(active ? app::core::utf8::u8s(u8"Чтение...") : readButtonText_);
    }

    if (readOverlayTimer_ != nullptr)
    {
        if (active)
            readOverlayTimer_->start();
        else
            readOverlayTimer_->stop();
    }

    if (readOverlay_ != nullptr)
    {
        if (active)
        {
            readOverlay_->setCursor(Qt::BusyCursor);
            readOverlayFrame_ = 0;
            ApplyReadOverlayLabelStyle(QColor(52, 64, 84), QColor(52, 64, 84, 48));
            UpdateReadOverlayGeometry();
            UpdateReadOverlayText();
            readOverlay_->show();
            readOverlay_->raise();
        }
        else
        {
            readOverlay_->hide();
        }
    }
}

bool PrimarySettingsTab::ReadInProgress() const
{
    return readInProgress_;
}

void PrimarySettingsTab::EnsureFeedbackFlashTimer()
{
    if (feedbackFlashTimer_ != nullptr || table_ == nullptr)
        return;

    feedbackFlashTimer_ = new QTimer(table_);
    feedbackFlashTimer_->setInterval(70);
    QObject::connect(feedbackFlashTimer_, &QTimer::timeout, [this]() {
        ++feedbackFlashStep_;
        const qreal strength = std::max(0.0, 1.0 - (feedbackFlashStep_ / 10.0));
        ApplyFeedbackFrameStyle(strength);
        if (strength <= 0.0)
        {
            feedbackFlashTimer_->stop();
            ApplyFeedbackFrameStyle();
            HideCenteredFeedbackOverlay();
        }
    });
}

void PrimarySettingsTab::ApplyBaseTableStyle()
{
    if (table_ == nullptr)
        return;

    const QColor baseBorder(208, 213, 221, 180);
    table_->setStyleSheet(buildPrimaryTableStyle(baseBorder));
}

void PrimarySettingsTab::UpdateFeedbackFrameGeometry()
{
    if (feedbackFrame_ == nullptr || table_ == nullptr)
        return;

    feedbackFrame_->setGeometry(table_->rect());
    feedbackFrame_->raise();
}

void PrimarySettingsTab::ApplyFeedbackFrameStyle(qreal flashStrength)
{
    if (feedbackFrame_ == nullptr)
        return;

    if (flashStrength <= 0.0 || !feedbackFlashColor_.isValid())
    {
        feedbackFrame_->hide();
        return;
    }

    const QColor baseBorder(208, 213, 221, 0);
    QColor borderColor = baseBorder;
    if (feedbackFlashColor_.isValid())
    {
        const auto mixChannel = [flashStrength](int base, int flash) {
            return base + static_cast<int>((flash - base) * flashStrength);
        };
        borderColor.setRed(mixChannel(baseBorder.red(), feedbackFlashColor_.red()));
        borderColor.setGreen(mixChannel(baseBorder.green(), feedbackFlashColor_.green()));
        borderColor.setBlue(mixChannel(baseBorder.blue(), feedbackFlashColor_.blue()));
        borderColor.setAlpha(mixChannel(baseBorder.alpha(), 255));
    }

    UpdateFeedbackFrameGeometry();
    feedbackFrame_->setStyleSheet(buildFeedbackFrameStyle(borderColor));
    feedbackFrame_->show();
}

void PrimarySettingsTab::StartFeedbackFlash(const QColor& color)
{
    if (table_ == nullptr)
        return;

    EnsureFeedbackFlashTimer();
    EnsureFeedbackFrame();
    feedbackFlashColor_ = color;
    feedbackFlashStep_ = 0;
    ApplyFeedbackFrameStyle(1.0);
    if (feedbackFlashTimer_ != nullptr)
        feedbackFlashTimer_->start();
}

void PrimarySettingsTab::SetActionFeedback(const QString& text, FeedbackTone tone)
{
    if (tone == FeedbackTone::Info)
        return;

    if (tone == FeedbackTone::Success)
    {
        StartFeedbackFlash(QColor(6, 118, 71));
    }
    else if (tone == FeedbackTone::Error)
    {
        StartFeedbackFlash(QColor(180, 35, 24));
        if (isReadErrorMessage(text))
            ShowCenteredFeedbackOverlay(text.trimmed(), QColor(180, 35, 24));
        else
            HideCenteredFeedbackOverlay();
    }
}

void PrimarySettingsTab::ClearActionFeedback()
{
    if (feedbackFlashTimer_ != nullptr)
        feedbackFlashTimer_->stop();
    feedbackFlashColor_ = QColor();
    feedbackFlashStep_ = 0;
    ApplyFeedbackFrameStyle();
    HideCenteredFeedbackOverlay();
}

void PrimarySettingsTab::ShowCenteredFeedbackOverlay(const QString& text, const QColor& color)
{
    EnsureReadOverlay();
    if (readOverlay_ == nullptr || readOverlayLabel_ == nullptr)
        return;

    if (readOverlayTimer_ != nullptr)
        readOverlayTimer_->stop();

    readOverlay_->setCursor(Qt::ArrowCursor);
    ApplyReadOverlayLabelStyle(color, color);
    readOverlayLabel_->setText(text);
    UpdateReadOverlayGeometry();
    readOverlay_->show();
    readOverlay_->raise();
}

void PrimarySettingsTab::HideCenteredFeedbackOverlay()
{
    if (readInProgress_)
        return;

    if (readOverlay_ != nullptr)
        readOverlay_->hide();
}

void PrimarySettingsTab::ApplyReadOverlayLabelStyle(const QColor& textColor, const QColor& borderColor)
{
    if (readOverlayLabel_ == nullptr)
        return;

    readOverlayLabel_->setStyleSheet(
        QStringLiteral(
            "QLabel {"
            " color: %1;"
            " background-color: rgba(255, 255, 255, 232);"
            " border: 1px solid %2;"
            " border-radius: 8px;"
            " padding: 10px 18px;"
            "}")
            .arg(textColor.name(), borderColor.name(QColor::HexArgb)));
}

void PrimarySettingsTab::ApplySensorVisuals()
{
    if (table_ == nullptr || sensorCombo_ == nullptr)
        return;

    const bool methaneSelected = sensorTypeFromCombo(sensorCombo_) == UiSensorType::CH4;
    const QColor currentColor = methaneSelected ? ::ui::theme::kSensorTypeCH4 : ::ui::theme::kSensorTypeCO;

    QPalette comboPalette = sensorCombo_->palette();
    comboPalette.setColor(QPalette::Base, currentColor);
    comboPalette.setColor(QPalette::Button, currentColor);
    comboPalette.setColor(QPalette::Highlight, currentColor);
    comboPalette.setColor(QPalette::Text, QColor(Qt::black));
    comboPalette.setColor(QPalette::ButtonText, QColor(Qt::black));
    comboPalette.setColor(QPalette::HighlightedText, QColor(Qt::black));
    sensorCombo_->setPalette(comboPalette);

    if (auto* comboView = sensorCombo_->view(); comboView != nullptr)
    {
        comboView->setStyleSheet(QStringLiteral(
            "QAbstractItemView::item:first { background-color: %1; color: black; }"
            "QAbstractItemView::item:last { background-color: %2; color: black; }"
            "QAbstractItemView::item:selected:first { background-color: %1; color: black; }"
            "QAbstractItemView::item:selected:last { background-color: %2; color: black; }")
                                     .arg(::ui::theme::kSensorTypeCH4.name(),
                                          ::ui::theme::kSensorTypeCO.name()));
    }

    sensorCombo_->setItemData(0, QBrush(::ui::theme::kSensorTypeCH4), Qt::BackgroundRole);
    sensorCombo_->setItemData(1, QBrush(::ui::theme::kSensorTypeCO), Qt::BackgroundRole);

    auto* sensorValueItem = table_->item(kPrimaryRowSensorType, 1);
    if (sensorValueItem != nullptr)
        sensorValueItem->setBackground(QBrush(currentColor));
}

void PrimarySettingsTab::ApplyReadResult(const app::presentation::settings::SettingsReadPresenter::Result& result)
{
    auto setPrimary = [this](int row, const QString& value) {
        if (table_ == nullptr)
            return;
        auto* item = table_->item(row, 1);
        if (item != nullptr)
            item->setText(value);
    };

    versionText_ = result.versionText;
    for (const auto& rowValue : result.values)
        setPrimary(rowValue.row, rowValue.value);

    if (ui_ != nullptr && result.sensorResource.has_value() && ui_->sensorResourceSpinBox != nullptr)
        ui_->sensorResourceSpinBox->setValue(*result.sensorResource);
    if (valveCombo_ != nullptr && result.valveIndex >= 0)
        valveCombo_->setCurrentIndex(result.valveIndex);
    if (classCombo_ != nullptr && result.classIndex >= 0)
        classCombo_->setCurrentIndex(result.classIndex);
    if (sensorCombo_ != nullptr && result.sensorIndex >= 0)
        sensorCombo_->setCurrentIndex(result.sensorIndex);
}

void PrimarySettingsTab::SyncUnifiedFromLegacy(const SyncContext& context)
{
    if (table_ == nullptr || syncInProgress_)
        return;

    syncInProgress_ = true;
    QSignalBlocker blocker(table_);

    auto setPrimaryValue = [this](int row, const QString& value) {
        auto* item = table_->item(row, 1);
        if (item != nullptr)
            item->setText(value);
    };
    auto setPrimaryIfEmpty = [this](int row, const QString& value) {
        auto* item = table_->item(row, 1);
        if (item != nullptr && item->text().trimmed().isEmpty())
            item->setText(value);
    };

    const QString versionText = versionText_.isEmpty() ? "n/a" : versionText_;
    setPrimaryValue(kPrimaryRowVersion, versionText);
    setPrimaryValue(kPrimaryRowDeviceClass, toLabel(deviceClassFromCombo(classCombo_)));
    setPrimaryValue(kPrimaryRowSensorType, toLabel(sensorTypeFromCombo(sensorCombo_)));
    setPrimaryValue(kPrimaryRowValveMode, toLabel(valveModeFromCombo(valveCombo_)));
    setPrimaryIfEmpty(kPrimaryRowAddress, "0");
    setPrimaryIfEmpty(kPrimaryRowSerial, "0");
    setPrimaryIfEmpty(kPrimaryRowThreshold1, "0");
    setPrimaryIfEmpty(kPrimaryRowThreshold2, "0");
    setPrimaryIfEmpty(kPrimaryRowOverload, "0");
    setPrimaryIfEmpty(kPrimaryRowTempThreshold1, QString::number(40));
    setPrimaryIfEmpty(kPrimaryRowTempThreshold2, QString::number(70));
    setPrimaryIfEmpty(kPrimaryRowTCompTemp1, QString::number(kDefaultTCompTemp1));
    setPrimaryIfEmpty(kPrimaryRowTCompTemp2, QString::number(kDefaultTCompTemp2));
    setPrimaryIfEmpty(kPrimaryRowTCompTemp3, QString::number(kDefaultTCompTemp3));
    setPrimaryIfEmpty(kPrimaryRowTCompCoeff1, app::core::localenumeric::formatDouble(kDefaultTCompCoeff1, 'f', 3));
    setPrimaryIfEmpty(kPrimaryRowTCompCoeff2, app::core::localenumeric::formatDouble(kDefaultTCompCoeff2, 'f', 3));
    setPrimaryIfEmpty(kPrimaryRowTCompCoeff3, app::core::localenumeric::formatDouble(kDefaultTCompCoeff3, 'f', 3));
    setPrimaryIfEmpty(kPrimaryRowTCompCoeff4, app::core::localenumeric::formatDouble(kDefaultTCompCoeff4, 'f', 3));

    int addrValue = 0;
    const bool okAddr = app::core::localenumeric::tryParseInt(table_->item(kPrimaryRowAddress, 1)->text(), &addrValue);
    int snValue = 0;
    const bool okSN = app::core::localenumeric::tryParseInt(table_->item(kPrimaryRowSerial, 1)->text(), &snValue);

    if (addrSpin_ != nullptr)
    {
        QSignalBlocker spinBlock(addrSpin_);
        addrSpin_->setValue(okAddr ? addrValue : addrSpin_->minimum());
        addrSpinLastValue_ = addrSpin_->value();
    }
    if (serialSpin_ != nullptr)
    {
        QSignalBlocker spinBlock(serialSpin_);
        serialSpin_->setValue(okSN ? snValue : serialSpin_->minimum());
        serialSpinLastValue_ = serialSpin_->value();
    }

    const bool methaneSensor = sensorTypeFromCombo(sensorCombo_) == UiSensorType::CH4;

    if (!context.registeredUser)
    {
        for (int row = 0; row < kPrimaryRowCount; ++row)
            table_->setRowHidden(
                row,
                row != kPrimaryRowVersion && row != kPrimaryRowAddress && row != kPrimaryRowValveMode);
    }
    else
    {
        table_->setRowHidden(kPrimaryRowVersion, false);
        table_->setRowHidden(kPrimaryRowAddress, false);
        table_->setRowHidden(kPrimaryRowSerial, !context.hasSerialNumber);
        table_->setRowHidden(kPrimaryRowThreshold1, !context.hasThresholds);
        table_->setRowHidden(kPrimaryRowThreshold2, !context.hasThresholds);
        table_->setRowHidden(kPrimaryRowOverload, !context.hasThresholds);
        table_->setRowHidden(kPrimaryRowTempThreshold1, !context.hasTempThresholds || !methaneSensor);
        table_->setRowHidden(kPrimaryRowTempThreshold2, !context.hasTempThresholds || !methaneSensor);
        table_->setRowHidden(kPrimaryRowDeviceClass, !context.hasDeviceClass);
        table_->setRowHidden(kPrimaryRowSensorType, !context.hasSensorType);
        table_->setRowHidden(kPrimaryRowValveMode, false);
        table_->setRowHidden(kPrimaryRowTCompTemp1, !context.hasTempComp || !methaneSensor);
        table_->setRowHidden(kPrimaryRowTCompTemp2, !context.hasTempComp || !methaneSensor);
        table_->setRowHidden(kPrimaryRowTCompTemp3, !context.hasTempComp || !methaneSensor);
        table_->setRowHidden(kPrimaryRowTCompCoeff1, !context.hasTempComp || !methaneSensor);
        table_->setRowHidden(kPrimaryRowTCompCoeff2, !context.hasTempComp || !methaneSensor);
        table_->setRowHidden(kPrimaryRowTCompCoeff3, !context.hasTempComp || !methaneSensor);
        table_->setRowHidden(kPrimaryRowTCompCoeff4, !context.hasTempComp || !methaneSensor);
    }

    ApplySensorVisuals();
    syncInProgress_ = false;
}

void PrimarySettingsTab::SyncLegacyFromUnified(int row)
{
    if (table_ == nullptr || row < 0 || row >= kPrimaryRowCount)
        return;

    auto* source = table_->item(row, 1);
    if (source == nullptr)
        return;

    syncInProgress_ = true;

    QString value = source->text();
    switch (row)
    {
    case kPrimaryRowVersion:
        break;
    case kPrimaryRowAddress:
        if (addrSpin_ != nullptr)
        {
            int parsed = 0;
            const bool ok = app::core::localenumeric::tryParseInt(value, &parsed);
            QSignalBlocker spinBlock(addrSpin_);
            addrSpin_->setValue(ok ? parsed : addrSpin_->minimum());
            addrSpinLastValue_ = addrSpin_->value();
            source->setText(QString::number(addrSpin_->value()));
        }
        break;
    case kPrimaryRowSerial:
        if (serialSpin_ != nullptr)
        {
            int parsed = 0;
            const bool ok = app::core::localenumeric::tryParseInt(value, &parsed);
            QSignalBlocker spinBlock(serialSpin_);
            serialSpin_->setValue(ok ? parsed : serialSpin_->minimum());
            serialSpinLastValue_ = serialSpin_->value();
            source->setText(QString::number(serialSpin_->value()));
        }
        break;
    case kPrimaryRowDeviceClass:
        if (classCombo_ != nullptr)
            source->setText(toLabel(deviceClassFromCombo(classCombo_)));
        break;
    case kPrimaryRowSensorType:
        if (sensorCombo_ != nullptr)
        {
            source->setText(toLabel(sensorTypeFromCombo(sensorCombo_)));
            ApplySensorVisuals();
        }
        break;
    case kPrimaryRowValveMode:
        if (valveCombo_ != nullptr)
            source->setText(toLabel(valveModeFromCombo(valveCombo_)));
        break;
    default:
        break;
    }

    syncInProgress_ = false;
}

void PrimarySettingsTab::SyncLegacyForVerification()
{
    if (table_ == nullptr)
        return;

    QSignalBlocker blockPrimary(table_);

    auto unifiedText = [this](int row) -> QString {
        auto* item = table_->item(row, 1);
        return item == nullptr ? QString() : item->text().trimmed();
    };
    auto setUnifiedText = [this](int row, const QString& value) {
        auto* item = table_->item(row, 1);
        if (item != nullptr)
            item->setText(value);
    };
    auto setUnifiedIfEmpty = [this](int row, const QString& value) {
        auto* item = table_->item(row, 1);
        if (item != nullptr && item->text().trimmed().isEmpty())
            item->setText(value);
    };

    QString address = unifiedText(kPrimaryRowAddress);
    if (address.isEmpty() && addrSpin_ != nullptr)
        address = QString::number(addrSpin_->value());
    if (address.isEmpty())
        address = "0";
    setUnifiedText(kPrimaryRowAddress, address);

    QString serial = unifiedText(kPrimaryRowSerial);
    if (serial.isEmpty() && serialSpin_ != nullptr)
        serial = QString::number(serialSpin_->value());
    if (serial.isEmpty())
        serial = "0";
    setUnifiedText(kPrimaryRowSerial, serial);
    setUnifiedIfEmpty(kPrimaryRowThreshold1, "0");
    setUnifiedIfEmpty(kPrimaryRowThreshold2, "0");
    setUnifiedIfEmpty(kPrimaryRowOverload, "0");
    setUnifiedIfEmpty(kPrimaryRowTempThreshold1, QString::number(40));
    setUnifiedIfEmpty(kPrimaryRowTempThreshold2, QString::number(70));

    const bool methaneSelected = sensorTypeFromCombo(sensorCombo_) == UiSensorType::CH4;
    if (methaneSelected)
    {
        setUnifiedIfEmpty(kPrimaryRowTCompTemp1, QString::number(kDefaultTCompTemp1));
        setUnifiedIfEmpty(kPrimaryRowTCompTemp2, QString::number(kDefaultTCompTemp2));
        setUnifiedIfEmpty(kPrimaryRowTCompTemp3, QString::number(kDefaultTCompTemp3));
        setUnifiedIfEmpty(kPrimaryRowTCompCoeff1, app::core::localenumeric::formatDouble(kDefaultTCompCoeff1, 'f', 3));
        setUnifiedIfEmpty(kPrimaryRowTCompCoeff2, app::core::localenumeric::formatDouble(kDefaultTCompCoeff2, 'f', 3));
        setUnifiedIfEmpty(kPrimaryRowTCompCoeff3, app::core::localenumeric::formatDouble(kDefaultTCompCoeff3, 'f', 3));
        setUnifiedIfEmpty(kPrimaryRowTCompCoeff4, app::core::localenumeric::formatDouble(kDefaultTCompCoeff4, 'f', 3));
    }
}

QString PrimarySettingsTab::ValueAt(int row) const
{
    if (table_ == nullptr)
        return {};
    auto* item = table_->item(row, 1);
    return item == nullptr ? QString() : item->text().trimmed();
}

void PrimarySettingsTab::SetValueAt(int row, const QString& value)
{
    if (table_ == nullptr || row < 0 || row >= table_->rowCount())
        return;

    auto* item = table_->item(row, 1);
    if (item == nullptr)
    {
        item = new QTableWidgetItem();
        table_->setItem(row, 1, item);
    }
    item->setText(value);
}

QTableWidget* PrimarySettingsTab::Table() const
{
    return table_;
}

QSpinBox* PrimarySettingsTab::AddressSpin() const
{
    return addrSpin_;
}

QSpinBox* PrimarySettingsTab::SerialSpin() const
{
    return serialSpin_;
}

QComboBox* PrimarySettingsTab::DeviceClassCombo() const
{
    return classCombo_;
}

QComboBox* PrimarySettingsTab::SensorTypeCombo() const
{
    return sensorCombo_;
}

QComboBox* PrimarySettingsTab::ValveModeCombo() const
{
    return valveCombo_;
}

bool& PrimarySettingsTab::SyncInProgressRef()
{
    return syncInProgress_;
}

void PrimarySettingsTab::HandleViewportEvent(QObject* watched, QEvent* event)
{
    if (table_ != nullptr &&
        event != nullptr &&
        (event->type() == QEvent::Resize || event->type() == QEvent::Show))
    {
        if (watched == table_->viewport())
            UpdateReadOverlayGeometry();
        if (watched == table_)
            UpdateFeedbackFrameGeometry();
    }
}

void PrimarySettingsTab::HandleSpinSyncArming(QObject* watched, QEvent* event, int spinButtonWidth)
{
    auto handle = [watched, event, spinButtonWidth](QSpinBox* spin, bool& armed) {
        if (spin == nullptr || watched != spin || event == nullptr)
            return;

        switch (event->type())
        {
        case QEvent::KeyPress:
        {
            auto* keyEvent = static_cast<QKeyEvent*>(event);
            armed = (keyEvent->key() == Qt::Key_Up || keyEvent->key() == Qt::Key_Down);
            break;
        }
        case QEvent::KeyRelease:
        {
            auto* keyEvent = static_cast<QKeyEvent*>(event);
            if (keyEvent->key() == Qt::Key_Up || keyEvent->key() == Qt::Key_Down)
                armed = false;
            break;
        }
        case QEvent::MouseButtonPress:
        {
            auto* mouseEvent = static_cast<QMouseEvent*>(event);
            const int x = mouseEvent->position().toPoint().x();
            armed = (x >= (spin->width() - spinButtonWidth));
            break;
        }
        case QEvent::MouseButtonRelease:
        case QEvent::FocusOut:
        case QEvent::Leave:
            armed = false;
            break;
        default:
            break;
        }
    };

    handle(addrSpin_, addrSpinSyncArmed_);
    handle(serialSpin_, serialSpinSyncArmed_);
}

void PrimarySettingsTab::NotifySettingsChanged() const
{
    if (callbacks_.onSettingsChanged)
        callbacks_.onSettingsChanged();
}

void PrimarySettingsTab::NotifySensorTypeChanged() const
{
    if (callbacks_.onSensorTypeChanged)
        callbacks_.onSensorTypeChanged();
}

void PrimarySettingsTab::NotifyTempCompChanged() const
{
    if (callbacks_.onTempCompChanged)
        callbacks_.onTempCompChanged();
}
} // namespace app::ui::tabs

