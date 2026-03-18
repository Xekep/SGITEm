#include "app/presentation/controllers/statusbarcoordinator.h"

#include <QLabel>

namespace app::presentation::controllers
{
void StatusBarCoordinator::Bind(QLabel* query, QLabel* response, QLabel* port)
{
    queryLabel = query;
    responseLabel = response;
    portLabel = port;
    presenter.Bind(queryLabel, responseLabel);
}

void StatusBarCoordinator::SetPort(const QString& text)
{
    if (portLabel != nullptr)
        portLabel->setText(text);
}

void StatusBarCoordinator::ClearPort()
{
    if (portLabel != nullptr)
        portLabel->clear();
}

void StatusBarCoordinator::SetQuery(const QString& text)
{
    if (queryLabel != nullptr)
        queryLabel->setText(text);
}

void StatusBarCoordinator::ClearQuery()
{
    presenter.ClearQuery();
}

void StatusBarCoordinator::SetPending(const QString& text)
{
    presenter.SetPending(text);
}

void StatusBarCoordinator::SetOk()
{
    presenter.SetOk();
}

void StatusBarCoordinator::SetNoReply()
{
    presenter.SetNoReply();
}

void StatusBarCoordinator::SetNA()
{
    presenter.SetNA();
}

void StatusBarCoordinator::ClearAll()
{
    presenter.ClearAll();
}
} // namespace app::presentation::controllers


