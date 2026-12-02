#ifndef APP_UI_TABS_PRIMARYSETTINGSFEEDBACK_H
#define APP_UI_TABS_PRIMARYSETTINGSFEEDBACK_H

#include <QColor>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>

class QAbstractButton;
class QLabel;
class QTableWidget;
class QWidget;

namespace app::ui::tabs
{
class PrimarySettingsFeedback final : public QObject
{
public:
    enum class Tone
    {
        Info,
        Success,
        Error,
        ReadError
    };

    PrimarySettingsFeedback();

    void Bind(QTableWidget& table, QAbstractButton* readButton);
    void SetReadInProgress(bool active);
    bool ReadInProgress() const;
    void ShowResult(const QString& text, Tone tone);
    void ClearResult();

private:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void UpdateOverlayGeometry();
    void UpdateFrameGeometry();
    void UpdateReadText();
    void SetOverlayLabelStyle(const QColor& textColor, const QColor& borderColor);
    void StartFlash(const QColor& color);
    void ApplyFlashStyle(qreal strength);
    void ShowCenteredError(const QString& text);
    void HideCenteredError();

    QPointer<QTableWidget> table_;
    QPointer<QAbstractButton> readButton_;
    QPointer<QWidget> overlay_;
    QPointer<QLabel> overlayLabel_;
    QPointer<QWidget> frame_;
    QTimer readTimer_;
    QTimer flashTimer_;
    QString readButtonText_;
    int readFrame_ = 0;
    int flashStep_ = 0;
    bool readInProgress_ = false;
    QColor flashColor_;
};
} // namespace app::ui::tabs

#endif // APP_UI_TABS_PRIMARYSETTINGSFEEDBACK_H
