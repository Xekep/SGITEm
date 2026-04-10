#include "app/ui/widgets/richtextpushbutton.h"

#include <QAbstractTextDocumentLayout>
#include <QPainter>
#include <QStyle>
#include <QStyleOptionButton>
#include <QStylePainter>
#include <QTextDocument>

namespace app::ui::widgets
{
namespace
{
void configureDocument(QTextDocument& document, const QString& richText, const QFont& font)
{
    document.setUndoRedoEnabled(false);
    document.setDocumentMargin(0.0);
    document.setDefaultFont(font);
    document.setHtml(richText);
}
} // namespace

RichTextPushButton::RichTextPushButton(QWidget* parent)
    : QPushButton(parent)
{
}

void RichTextPushButton::setRichText(const QString& richText)
{
    if (richText_ == richText)
        return;

    richText_ = richText;
    updateGeometry();
    update();
}

QSize RichTextPushButton::sizeHint() const
{
    if (richText_.isEmpty())
        return QPushButton::sizeHint();

    QStyleOptionButton option;
    initStyleOption(&option);
    option.text.clear();

    const QSize textSize = richTextSize();
    return style()->sizeFromContents(QStyle::CT_PushButton, &option, textSize, this);
}

QSize RichTextPushButton::minimumSizeHint() const
{
    return sizeHint();
}

void RichTextPushButton::paintEvent(QPaintEvent* event)
{
    if (richText_.isEmpty())
    {
        QPushButton::paintEvent(event);
        return;
    }

    Q_UNUSED(event);

    QStylePainter painter(this);
    QStyleOptionButton option;
    initStyleOption(&option);
    option.text.clear();
    painter.drawControl(QStyle::CE_PushButton, option);

    QTextDocument document;
    configureDocument(document, richText_, font());
    const QRect contentsRect = style()->subElementRect(QStyle::SE_PushButtonContents, &option, this);
    document.setTextWidth(contentsRect.width());

    QPointF origin(contentsRect.left() + (contentsRect.width() - document.idealWidth()) / 2.0,
                   contentsRect.top() + (contentsRect.height() - document.size().height()) / 2.0);

    if (option.state.testFlag(QStyle::State_Sunken) || option.state.testFlag(QStyle::State_On))
    {
        origin.rx() += style()->pixelMetric(QStyle::PM_ButtonShiftHorizontal, &option, this);
        origin.ry() += style()->pixelMetric(QStyle::PM_ButtonShiftVertical, &option, this);
    }

    QAbstractTextDocumentLayout::PaintContext context;
    context.palette = palette();
    if (!isEnabled())
    {
        context.palette.setColor(QPalette::Text, palette().color(QPalette::Disabled, QPalette::ButtonText));
    }

    painter.save();
    painter.translate(origin);
    document.documentLayout()->draw(&painter, context);
    painter.restore();
}

QSize RichTextPushButton::richTextSize() const
{
    QTextDocument document;
    configureDocument(document, richText_, font());
    return QSize(qRound(document.idealWidth()), qRound(document.size().height()));
}
} // namespace app::ui::widgets
