#ifndef APP_UI_CONTROLLERS_STATUSBARCOORDINATOR_H
#define APP_UI_CONTROLLERS_STATUSBARCOORDINATOR_H

#include "app/presentation/namespacealiases.h"
#include <QString>

class QLabel;

#include "app/presentation/presenters/statusbarpresenter.h"

namespace app::presentation::controllers
{
class StatusBarCoordinator
{
public:
    void Bind(QLabel* query, QLabel* response, QLabel* port);
    void SetPort(const QString& text);
    void ClearPort();
    void SetQuery(const QString& text);
    void ClearQuery();
    void SetPending(const QString& text);
    void SetOk();
    void SetNoReply();
    void SetNA();
    void ClearAll();

private:
    QLabel* queryLabel = nullptr;
    QLabel* responseLabel = nullptr;
    QLabel* portLabel = nullptr;
    app::ui::presenters::StatusBarPresenter presenter;
};
} // namespace app::presentation::controllers

#endif // APP_UI_CONTROLLERS_STATUSBARCOORDINATOR_H



