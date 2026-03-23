#ifndef APP_ORCHESTRATION_SINGLEINSTANCESERVICE_H
#define APP_ORCHESTRATION_SINGLEINSTANCESERVICE_H

#include <memory>

#include <QPointer>
#include <QString>

class QLocalServer;
class QLockFile;
class QWidget;

namespace app::orchestration
{
class SingleInstanceService
{
public:
    enum class StartupResult
    {
        PrimaryInstance,
        ExistingInstanceHandled,
        StartupFailed
    };

    SingleInstanceService();
    ~SingleInstanceService();

    StartupResult Initialize(QWidget* mainWindow);

private:
    static QString MakeInstanceKey();

    bool RequestRunningInstanceActivation(int attempts = 1) const;
    void HandleNewConnection();
    void BringWindowToFront() const;

private:
    QString activationServerName_;
    QPointer<QWidget> mainWindow_;
    std::unique_ptr<QLockFile> lockFile_;
    std::unique_ptr<QLocalServer> activationServer_;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_SINGLEINSTANCESERVICE_H
