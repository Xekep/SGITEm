#ifndef APP_UI_WIDGETS_RICHTEXTPUSHBUTTON_H
#define APP_UI_WIDGETS_RICHTEXTPUSHBUTTON_H

#include <QPushButton>

namespace app::ui::widgets
{
class RichTextPushButton : public QPushButton
{
public:
    explicit RichTextPushButton(QWidget* parent = nullptr);

    void setRichText(const QString& richText);
    QString richText() const { return richText_; }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QSize richTextSize() const;

private:
    QString richText_;
};
} // namespace app::ui::widgets

using RichTextPushButton = app::ui::widgets::RichTextPushButton;

#endif // APP_UI_WIDGETS_RICHTEXTPUSHBUTTON_H
