#include <QCoreApplication>
#include <cstdio>

#include "keygen/keygenconfig.h"

namespace
{
int fail(const char* message)
{
    std::fprintf(stderr, "%s\n", message);
    return 1;
}
}

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);

    using app::keygen::KeyGenConfig;

    KeyGenConfig remoteHttp;
    remoteHttp.apiHost = QStringLiteral("example.com");
    remoteHttp.apiPort = 8080;
    remoteHttp.apiToken = QStringLiteral("token");
    remoteHttp.apiUseHttps = false;
    if (remoteHttp.apiValidationError().isEmpty())
        return fail("remote HTTP API must be rejected");

    KeyGenConfig localHttp;
    localHttp.apiHost = QStringLiteral("localhost");
    localHttp.apiPort = 8080;
    localHttp.apiToken = QStringLiteral("token");
    localHttp.apiUseHttps = false;
    if (!localHttp.apiValidationError().isEmpty())
        return fail("localhost HTTP API should remain allowed");

    const QString normalized = KeyGenConfig::NormalizeKeyMaterial(
        QStringLiteral("-----BEGIN KEY-----\nabc123\n-----END KEY-----\n"));
    if (normalized != QStringLiteral("abc123"))
        return fail("key material normalization failed");

    return 0;
}
