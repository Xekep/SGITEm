#include "app/orchestration/singleinstanceservice.h"

#include <algorithm>

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include <QWidget>
#include <QWindow>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace app::orchestration
{
namespace
{
constexpr int kActivationRequestAttempts = 3;
constexpr int kActivationConnectTimeoutMs = 80;
constexpr int kActivationWriteTimeoutMs = 80;
constexpr int kActivationRetryDelayMs = 40;

#ifdef Q_OS_WIN
void bringNativeWindowToFront(QWidget* window)
{
    if (window == nullptr)
        return;

    const HWND hwnd = HWND(window->winId());
    if (hwnd == nullptr)
        return;

    if (::IsIconic(hwnd))
        ::ShowWindow(hwnd, SW_RESTORE);
    else
        ::ShowWindow(hwnd, SW_SHOW);

    ::SetWindowPos(hwnd,
                   HWND_TOPMOST,
                   0,
                   0,
                   0,
                   0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    ::SetWindowPos(hwnd,
                   HWND_NOTOPMOST,
                   0,
                   0,
                   0,
                   0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    ::BringWindowToTop(hwnd);
    ::SetForegroundWindow(hwnd);
    ::SetActiveWindow(hwnd);
    ::SetFocus(hwnd);
}
#endif
}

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
        if (RequestRunningInstanceActivation(kActivationRequestAttempts))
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
    const int boundedAttempts = std::max(1, attempts);
    for (int attempt = 0; attempt < boundedAttempts; ++attempt)
    {
        QLocalSocket socket;
        socket.connectToServer(activationServerName_);
        if (socket.waitForConnected(kActivationConnectTimeoutMs))
        {
#ifdef Q_OS_WIN
            ::AllowSetForegroundWindow(ASFW_ANY);
#endif
            socket.write("activate");
            socket.flush();
            socket.waitForBytesWritten(kActivationWriteTimeoutMs);
            socket.disconnectFromServer();
            return true;
        }

        if (attempt + 1 < boundedAttempts)
            QThread::msleep(kActivationRetryDelayMs);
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
            QTimer::singleShot(0, activationServer_.get(), [this]() { BringWindowToFront(); });
            connection->disconnectFromServer();
        });

        if (connection->bytesAvailable() > 0)
        {
            connection->readAll();
            QTimer::singleShot(0, activationServer_.get(), [this]() { BringWindowToFront(); });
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
#ifdef Q_OS_WIN
    bringNativeWindowToFront(window);
#endif
}
} // namespace app::orchestration
