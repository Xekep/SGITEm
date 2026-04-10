#include "app/presentation/presenters/statusbarpresenter.h"

#include <QFont>
#include <QLabel>
#include "app/core/utf8text.h"

namespace app::presentation::presenters
{
void StatusBarPresenter::Bind(QLabel* queryLabel, QLabel* responseLabel)
{
    queryStatus = queryLabel;
    responseStatus = responseLabel;
}

void StatusBarPresenter::SetOk() const
{
    if (responseStatus == nullptr)
        return;

    responseStatus->setText(app::core::utf8::u8s(u8"ОК"));
    responseStatus->setStyleSheet(QString());
    QFont font = responseStatus->font();
    font.setBold(true);
    responseStatus->setFont(font);
}

void StatusBarPresenter::SetNoReply() const
{
    if (responseStatus == nullptr)
        return;

    responseStatus->setText(app::core::utf8::u8s(u8"ОБРЫВ"));
    responseStatus->setStyleSheet(QString());
    QFont font = responseStatus->font();
    font.setBold(true);
    responseStatus->setFont(font);
}

void StatusBarPresenter::SetNA() const
{
    // Keep last definitive status (OK/OBRIV) to avoid transient NA blinking.
}

void StatusBarPresenter::SetPending(const QString& text) const
{
    SetNA();
    if (queryStatus != nullptr)
        queryStatus->setText(text);
}

void StatusBarPresenter::ClearQuery() const
{
    if (queryStatus != nullptr)
        queryStatus->clear();
}

void StatusBarPresenter::ClearAll() const
{
    if (queryStatus != nullptr)
        queryStatus->clear();
    if (responseStatus != nullptr)
    {
        responseStatus->clear();
        responseStatus->setStyleSheet(QString());
    }
}
} // namespace app::presentation::presenters


