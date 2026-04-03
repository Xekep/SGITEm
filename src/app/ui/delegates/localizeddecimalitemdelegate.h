#ifndef APP_UI_DELEGATES_LOCALIZEDDECIMALITEMDELEGATE_H
#define APP_UI_DELEGATES_LOCALIZEDDECIMALITEMDELEGATE_H

#include <algorithm>

#include <QLineEdit>
#include <QSignalBlocker>
#include <QStyledItemDelegate>

#include "app/core/localenumeric.h"

namespace app::ui::delegates
{
class LocalizedDecimalItemDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QWidget* createEditor(QWidget* parent,
                          const QStyleOptionViewItem& option,
                          const QModelIndex& index) const override
    {
        QWidget* editor = QStyledItemDelegate::createEditor(parent, option, index);
        auto* lineEdit = qobject_cast<QLineEdit*>(editor);
        if (lineEdit == nullptr)
            return editor;

        lineEdit->setInputMethodHints(lineEdit->inputMethodHints() | Qt::ImhFormattedNumbersOnly);
        QObject::connect(lineEdit, &QLineEdit::textEdited, lineEdit, [lineEdit](const QString& text) {
            const QString normalized = app::core::localenumeric::normalizeDecimalText(text);
            if (normalized == text)
                return;

            const int cursorPosition = lineEdit->cursorPosition();
            const QSignalBlocker blocker(lineEdit);
            lineEdit->setText(normalized);
            lineEdit->setCursorPosition(std::min(cursorPosition, static_cast<int>(normalized.size())));
        });
        return editor;
    }

    void setEditorData(QWidget* editor, const QModelIndex& index) const override
    {
        QStyledItemDelegate::setEditorData(editor, index);
        auto* lineEdit = qobject_cast<QLineEdit*>(editor);
        if (lineEdit == nullptr)
            return;

        const QString normalized = app::core::localenumeric::normalizeDecimalText(lineEdit->text());
        if (normalized == lineEdit->text())
            return;

        const QSignalBlocker blocker(lineEdit);
        lineEdit->setText(normalized);
    }

    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override
    {
        auto* lineEdit = qobject_cast<QLineEdit*>(editor);
        if (lineEdit != nullptr)
        {
            const QString normalized = app::core::localenumeric::normalizeDecimalText(lineEdit->text());
            if (normalized != lineEdit->text())
            {
                const QSignalBlocker blocker(lineEdit);
                lineEdit->setText(normalized);
            }
        }
        QStyledItemDelegate::setModelData(editor, model, index);
    }
};
} // namespace app::ui::delegates

#endif // APP_UI_DELEGATES_LOCALIZEDDECIMALITEMDELEGATE_H
