#include "app/ui/windows/primarysettingsfeedback.h"

#include "app/core/utf8text.h"

#include <QAbstractButton>
#include <QEvent>
#include <QFont>
#include <QLabel>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace app::ui::tabs
{
namespace
{
constexpr int kFlashSteps = 10;
const QColor kSuccessColor(6, 118, 71);
const QColor kErrorColor(180, 35, 24);
const QColor kReadTextColor(52, 64, 84);
const QColor kReadBorderColor(52, 64, 84, 48);

const QStringList& readFrames()
{
    static const QStringList frames = {
        app::core::utf8::u8s(u8"Чтение настроек"),
        app::core::utf8::u8s(u8"Чтение настроек."),
        app::core::utf8::u8s(u8"Чтение настроек.."),
        app::core::utf8::u8s(u8"Чтение настроек...")
    };
    return frames;
}
}

PrimarySettingsFeedback::PrimarySettingsFeedback()
{
    readTimer_.setInterval(240);
    connect(&readTimer_, &QTimer::timeout, this, [this]() {
        if (overlay_ != nullptr && overlay_->isVisible())
        {
            readFrame_ = (readFrame_ + 1) % readFrames().size();
            UpdateReadText();
        }
    });

    flashTimer_.setInterval(70);
    connect(&flashTimer_, &QTimer::timeout, this, [this]() {
        if (++flashStep_ >= kFlashSteps)
        {
            ClearResult();
            return;
        }
        ApplyFlashStyle(1.0 - static_cast<qreal>(flashStep_) / kFlashSteps);
    });
}

void PrimarySettingsFeedback::Bind(QTableWidget& table, QAbstractButton* readButton)
{
    table_ = &table;
    readButton_ = readButton;
    if (readButton_ != nullptr)
        readButtonText_ = readButton_->text();

    auto* viewport = table.viewport();
    overlay_ = new QWidget(viewport);
    overlay_->setObjectName("primaryReadOverlay");
    overlay_->setStyleSheet("background-color: rgba(255, 255, 255, 196);");
    overlay_->setCursor(Qt::BusyCursor);

    auto* layout = new QVBoxLayout(overlay_);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->addStretch(1);
    overlayLabel_ = new QLabel(overlay_);
    overlayLabel_->setAlignment(Qt::AlignCenter);
    QFont overlayFont = overlayLabel_->font();
    overlayFont.setBold(true);
    overlayFont.setPointSize(std::max(overlayFont.pointSize(), 11));
    overlayLabel_->setFont(overlayFont);
    overlayLabel_->setMinimumWidth(230);
    layout->addWidget(overlayLabel_, 0, Qt::AlignCenter);
    layout->addStretch(1);
    SetOverlayLabelStyle(kReadTextColor, kReadBorderColor);
    UpdateReadText();
    overlay_->hide();

    frame_ = new QWidget(&table);
    frame_->setObjectName("primaryFeedbackFrame");
    frame_->setAttribute(Qt::WA_TransparentForMouseEvents);
    frame_->hide();

    table.installEventFilter(this);
    viewport->installEventFilter(this);
    UpdateOverlayGeometry();
    UpdateFrameGeometry();
    if (readInProgress_)
        SetReadInProgress(true);
}

void PrimarySettingsFeedback::SetReadInProgress(bool active)
{
    readInProgress_ = active;
    if (readButton_ != nullptr)
    {
        if (readButtonText_.isEmpty())
            readButtonText_ = readButton_->text();
        readButton_->setEnabled(!active);
        readButton_->setText(active ? app::core::utf8::u8s(u8"Чтение...") : readButtonText_);
    }

    if (!active)
    {
        readTimer_.stop();
        if (overlay_ != nullptr)
            overlay_->hide();
        return;
    }
    if (overlay_ == nullptr)
        return;

    overlay_->setCursor(Qt::BusyCursor);
    readFrame_ = 0;
    SetOverlayLabelStyle(kReadTextColor, kReadBorderColor);
    UpdateOverlayGeometry();
    UpdateReadText();
    overlay_->show();
    overlay_->raise();
    readTimer_.start();
}

bool PrimarySettingsFeedback::ReadInProgress() const
{
    return readInProgress_;
}

void PrimarySettingsFeedback::ShowResult(const QString& text, Tone tone)
{
    switch (tone)
    {
    case Tone::Info:
        return;
    case Tone::Success:
        StartFlash(kSuccessColor);
        return;
    case Tone::Error:
        StartFlash(kErrorColor);
        HideCenteredError();
        return;
    case Tone::ReadError:
        StartFlash(kErrorColor);
        ShowCenteredError(text.trimmed());
        return;
    }
}

void PrimarySettingsFeedback::ClearResult()
{
    flashTimer_.stop();
    if (frame_ != nullptr)
        frame_->hide();
    HideCenteredError();
}

bool PrimarySettingsFeedback::eventFilter(QObject* watched, QEvent* event)
{
    if (table_ != nullptr && (event->type() == QEvent::Resize || event->type() == QEvent::Show))
    {
        if (watched == table_->viewport())
            UpdateOverlayGeometry();
        else if (watched == table_)
            UpdateFrameGeometry();
    }
    return QObject::eventFilter(watched, event);
}

void PrimarySettingsFeedback::UpdateOverlayGeometry()
{
    if (overlay_ != nullptr && table_ != nullptr)
    {
        overlay_->setGeometry(table_->viewport()->rect());
        overlay_->raise();
    }
}

void PrimarySettingsFeedback::UpdateFrameGeometry()
{
    if (frame_ != nullptr && table_ != nullptr)
    {
        frame_->setGeometry(table_->rect());
        frame_->raise();
    }
}

void PrimarySettingsFeedback::UpdateReadText()
{
    if (overlayLabel_ != nullptr)
        overlayLabel_->setText(readFrames().at(readFrame_));
}

void PrimarySettingsFeedback::SetOverlayLabelStyle(const QColor& textColor, const QColor& borderColor)
{
    if (overlayLabel_ == nullptr)
        return;

    overlayLabel_->setStyleSheet(QStringLiteral(
        "QLabel {"
        " color: %1;"
        " background-color: rgba(255, 255, 255, 232);"
        " border: 1px solid %2;"
        " border-radius: 8px;"
        " padding: 10px 18px;"
        "}").arg(textColor.name(), borderColor.name(QColor::HexArgb)));
}

void PrimarySettingsFeedback::StartFlash(const QColor& color)
{
    if (frame_ == nullptr)
        return;

    flashColor_ = color;
    flashStep_ = 0;
    ApplyFlashStyle(1.0);
    flashTimer_.start();
}

void PrimarySettingsFeedback::ApplyFlashStyle(qreal strength)
{
    if (frame_ == nullptr)
        return;

    const auto mixChannel = [strength](int base, int flash) {
        return base + static_cast<int>((flash - base) * strength);
    };
    const QColor borderColor(
        mixChannel(208, flashColor_.red()),
        mixChannel(213, flashColor_.green()),
        mixChannel(221, flashColor_.blue()),
        mixChannel(0, 255));

    UpdateFrameGeometry();
    frame_->setStyleSheet(QStringLiteral(
        "QWidget#primaryFeedbackFrame {"
        " background: transparent;"
        " border: 2px solid %1;"
        " border-radius: 6px;"
        "}").arg(borderColor.name(QColor::HexArgb)));
    frame_->show();
}

void PrimarySettingsFeedback::ShowCenteredError(const QString& text)
{
    if (overlay_ == nullptr || overlayLabel_ == nullptr)
        return;

    readTimer_.stop();
    overlay_->setCursor(Qt::ArrowCursor);
    SetOverlayLabelStyle(kErrorColor, kErrorColor);
    overlayLabel_->setText(text);
    UpdateOverlayGeometry();
    overlay_->show();
    overlay_->raise();
}

void PrimarySettingsFeedback::HideCenteredError()
{
    if (!readInProgress_ && overlay_ != nullptr)
        overlay_->hide();
}
} // namespace app::ui::tabs
