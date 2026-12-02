#ifndef APP_UI_TABS_PRIMARYSETTINGSTAB_H
#define APP_UI_TABS_PRIMARYSETTINGSTAB_H

#include <functional>

#include <QString>

#include "app/presentation/presenters/settings/settingsreadpresenter.h"
#include "app/ui/windows/primarysettingsfeedback.h"

class QComboBox;
class QEvent;
class QObject;
class QSpinBox;
class QTableWidget;

namespace Ui
{
class MainWindow;
}

namespace app::ui::tabs
{
class PrimarySettingsTab
{
public:
    using FeedbackTone = PrimarySettingsFeedback::Tone;

    struct Callbacks
    {
        std::function<void()> onSettingsChanged;
        std::function<void()> onSensorTypeChanged;
        std::function<void()> onTempCompChanged;
    };

    struct SyncContext
    {
        bool registeredUser = false;
        bool hasSerialNumber = false;
        bool hasThresholds = false;
        bool hasTempThresholds = false;
        bool hasTempComp = false;
        bool hasDeviceClass = false;
        bool hasSensorType = false;
    };

    explicit PrimarySettingsTab(Ui::MainWindow* ui);

    void SetupLayout(QObject* eventFilterTarget, const Callbacks& callbacks);
    void EnsureDefaultSensorSelection();

    void ApplyReadResult(const app::presentation::settings::SettingsReadPresenter::Result& result);
    void SyncUnifiedFromLegacy(const SyncContext& context);
    void SyncLegacyFromUnified(int row);
    void SyncLegacyForVerification();

    void SetReadInProgress(bool active);
    bool ReadInProgress() const;
    bool IsCurrent() const;

    void HandleSpinSyncArming(QObject* watched, QEvent* event, int spinButtonWidth);
    void SetActionFeedback(const QString& text, FeedbackTone tone);
    void ClearActionFeedback();

    QString ValueAt(int row) const;
    void SetValueAt(int row, const QString& value);

    QTableWidget* Table() const;
    QSpinBox* AddressSpin() const;
    QSpinBox* SerialSpin() const;
    QComboBox* DeviceClassCombo() const;
    QComboBox* SensorTypeCombo() const;
    QComboBox* ValveModeCombo() const;

    bool& SyncInProgressRef();

private:
    void BuildUnifiedTable(QObject* eventFilterTarget);
    void ApplySensorVisuals();
    void NotifySettingsChanged() const;
    void NotifySensorTypeChanged() const;
    void NotifyTempCompChanged() const;

    Ui::MainWindow* ui_ = nullptr;
    Callbacks callbacks_;
    QTableWidget* table_ = nullptr;
    PrimarySettingsFeedback feedback_;
    QSpinBox* addrSpin_ = nullptr;
    QSpinBox* serialSpin_ = nullptr;
    QComboBox* classCombo_ = nullptr;
    QComboBox* sensorCombo_ = nullptr;
    QComboBox* valveCombo_ = nullptr;
    QString versionText_ = "n/a";
    bool syncInProgress_ = false;
    bool spinPairSyncInProgress_ = false;
    int addrSpinLastValue_ = 0;
    int serialSpinLastValue_ = 0;
    bool addrSpinSyncArmed_ = false;
    bool serialSpinSyncArmed_ = false;
};
} // namespace app::ui::tabs

#endif // APP_UI_TABS_PRIMARYSETTINGSTAB_H
