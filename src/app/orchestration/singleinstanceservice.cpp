#include "app/orchestration/singleinstanceservice.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QStandardPaths>
#include <QThread>
#include <QWidget>
#include <QWindow>

namespace app::orchestration
{
SingleInstanceService::SingleInstanceService() = default;

SingleInstanceService::~SingleInstanceService() = default;

SingleInstanceService::StartupResult SingleInstanceService::Initialize(QWidget* mainWindow)
{
    mainWindow_ = mainWindow;

    const QString instanceKey = MakeInstanceKey();
    activationServerName_ = instanceKey + "_activate";

    const QString lockDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    lockFile_ = std::make_unique<QLockFile>(QDir(lockDir).filePath(instanceKey + ".lock"));
    lockFile_->setStaleLockTime(30 * 1000);

    if (!lockFile_->tryLock())
    {
        if (RequestRunningInstanceActivation(10))
            return StartupResult::ExistingInstanceHandled;

        const bool recovered = lockFile_->removeStaleLockFile() && lockFile_->tryLock();
        if (!recovered)
            return StartupResult::ExistingInstanceHandled;
    }

    activationServer_ = std::make_unique<QLocalServer>();
    QObject::connect(activationServer_.get(),
                     &QLocalServer::newConnection,
                     activationServer_.get(),
                     [this]() { HandleNewConnection(); });

    QLocalServer::removeServer(activationServerName_);
    if (!activationServer_->listen(activationServerName_))
    {
        QLocalServer::removeServer(activationServerName_);
        if (!activationServer_->listen(activationServerName_))
            return StartupResult::StartupFailed;
    }

    return StartupResult::PrimaryInstance;
}

QString SingleInstanceService::MakeInstanceKey()
{
    const QString appPath = QDir::cleanPath(QCoreApplication::applicationFilePath()).toLower();
    const QByteArray hash = QCryptographicHash::hash(appPath.toUtf8(), QCryptographicHash::Sha1).toHex();
    return QStringLiteral("SGITEM_%1").arg(QString::fromLatin1(hash.left(16)));
}

bool SingleInstanceService::RequestRunningInstanceActivation(int attempts) const
{
    for (int attempt = 0; attempt < attempts; ++attempt)
    {
        QLocalSocket socket;
        socket.connectToServer(activationServerName_);
        if (socket.waitForConnected(150))
        {
            socket.write("activate");
            socket.flush();
            socket.waitForBytesWritten(150);
            socket.disconnectFromServer();
            return true;
        }

        if (attempt + 1 < attempts)
            QThread::msleep(100);
    }

    return false;
}

void SingleInstanceService::HandleNewConnection()
{
    if (!activationServer_)
        return;

    while (QLocalSocket* connection = activationServer_->nextPendingConnection())
    {
        QObject::connect(connection, &QLocalSocket::disconnected, connection, &QObject::deleteLater);
        QObject::connect(connection, &QLocalSocket::readyRead, activationServer_.get(), [this, connection]() {
            connection->readAll();
            BringWindowToFront();
            connection->disconnectFromServer();
        });

        if (connection->bytesAvailable() > 0)
        {
            connection->readAll();
            BringWindowToFront();
            connection->disconnectFromServer();
        }
    }
}

void SingleInstanceService::BringWindowToFront() const
{
    if (mainWindow_.isNull())
        return;

    QWidget* window = mainWindow_.data();
    if (window->isMinimized())
        window->showNormal();
    if (!window->isVisible())
        window->show();

    window->raise();
    window->activateWindow();
    if (QWindow* handle = window->windowHandle())
    {
        handle->raise();
        handle->requestActivate();
    }
}
} // namespace app::orchestration
