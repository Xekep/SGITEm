#ifndef APP_UI_PRESENTERS_STATUSBARPRESENTER_H
#define APP_UI_PRESENTERS_STATUSBARPRESENTER_H

#include "app/presentation/namespacealiases.h"
#include <QString>

class QLabel;

namespace app::presentation::presenters
{
class StatusBarPresenter
{
public:
    void Bind(QLabel* queryLabel, QLabel* responseLabel);
    void SetOk() const;
    void SetNoReply() const;
    void SetNA() const;
    void SetPending(const QString& text) const;
    void ClearQuery() const;
    void ClearAll() const;

private:
    QLabel* queryStatus = nullptr;
    QLabel* responseStatus = nullptr;
};
} // namespace app::presentation::presenters

#endif // APP_UI_PRESENTERS_STATUSBARPRESENTER_H



