#ifndef APP_UI_TABS_PRIMARYSETTINGSTAB_H
#define APP_UI_TABS_PRIMARYSETTINGSTAB_H

#include <functional>

#include <QColor>
#include <QString>

#include "app/presentation/presenters/settings/settingsreadpresenter.h"

class QComboBox;
class QEvent;
class QObject;
class QSpinBox;
class QTableWidget;
class QWidget;
class QLabel;
class QTimer;

namespace Ui
{
class MainWindow;
}

namespace app::ui::tabs
{
class PrimarySettingsTab
{
public:
    enum class FeedbackTone
    {
        Info,
        Success,
        Error
    };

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

    void UpdateReadOverlayGeometry();
    void UpdateReadOverlayText();
    void HandleViewportEvent(QObject* watched, QEvent* event);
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
    void EnsureReadOverlay();
    void EnsureFeedbackFrame();
    void EnsureFeedbackFlashTimer();
    void ApplyBaseTableStyle();
    void UpdateFeedbackFrameGeometry();
    void ApplyFeedbackFrameStyle(qreal flashStrength = 0.0);
    void StartFeedbackFlash(const QColor& color);
    void ShowCenteredFeedbackOverlay(const QString& text, const QColor& color);
    void HideCenteredFeedbackOverlay();
    void ApplyReadOverlayLabelStyle(const QColor& textColor, const QColor& borderColor);
    void ApplySensorVisuals();
    void NotifySettingsChanged() const;
    void NotifySensorTypeChanged() const;
    void NotifyTempCompChanged() const;

    Ui::MainWindow* ui_ = nullptr;
    Callbacks callbacks_;
    QTableWidget* table_ = nullptr;
    QWidget* readOverlay_ = nullptr;
    QWidget* feedbackFrame_ = nullptr;
    QLabel* readOverlayLabel_ = nullptr;
    QTimer* readOverlayTimer_ = nullptr;
    QTimer* feedbackFlashTimer_ = nullptr;
    QSpinBox* addrSpin_ = nullptr;
    QSpinBox* serialSpin_ = nullptr;
    QComboBox* classCombo_ = nullptr;
    QComboBox* sensorCombo_ = nullptr;
    QComboBox* valveCombo_ = nullptr;
    QString versionText_ = "n/a";
    QString readButtonText_;
    bool syncInProgress_ = false;
    bool spinPairSyncInProgress_ = false;
    int addrSpinLastValue_ = 0;
    int serialSpinLastValue_ = 0;
    bool addrSpinSyncArmed_ = false;
    bool serialSpinSyncArmed_ = false;
    int readOverlayFrame_ = 0;
    bool readInProgress_ = false;
    int feedbackFlashStep_ = 0;
    QColor feedbackFlashColor_;
};
} // namespace app::ui::tabs

#endif // APP_UI_TABS_PRIMARYSETTINGSTAB_H
