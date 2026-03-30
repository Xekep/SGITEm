#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>

#include "crypto/qrsaencryption.h"
#include "keygen/encrypt.h"
#include "keygen/keycapabilities.h"
#include "keygen/keygen.h"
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

    QByteArray publicKeyBytes;
    QByteArray privateKeyBytes;
    if (!QRSAEncryption::generatePairKey(
            publicKeyBytes,
            privateKeyBytes,
            QByteArrayLiteral("sgitem-keycaps-smoke"),
            QRSAEncryption::Rsa::RSA_1024))
    {
        return fail("failed to generate deterministic RSA pair");
    }

    app::keygen::KeyGenConfig config;
    config.localGenerationMode = true;
    config.publicKey = QString::fromUtf8(publicKeyBytes.toBase64());
    config.privateKey = QString::fromUtf8(privateKeyBytes.toBase64());

    const app::keygen::KeyCapabilitiesMask mask =
        app::keygen::capabilityMask(app::keygen::KeyCapability::SerialNumber) |
        app::keygen::capabilityMask(app::keygen::KeyCapability::Thresholds) |
        app::keygen::capabilityMask(app::keygen::KeyCapability::Calibration);

    app::keygen::KeyGenerator generator;
    generator.SetOrganisationID(42);
    generator.SetOrganisationName(QStringLiteral("ООО Тест"));
    generator.SetHWID(QStringLiteral("0123456789abcdef0123456789abcdef01234567"));
    generator.SetExpireDate(QStringLiteral("31-12-2028"));
    generator.SetCapabilitiesMask(mask);

    QString buildError;
    const QString encodedKey = generator.BuildKey(config, &buildError);
    if (encodedKey.isEmpty())
        return fail("BuildKey returned empty payload");

    app::keygen::KeyGenerator parsed;
    QString parseError;
    if (!parsed.ParseKey(encodedKey, config, &parseError))
        return fail("ParseKey failed for a just-built key");

    if (parsed.GetCapabilitiesMask() != mask)
        return fail("capabilities mask roundtrip failed");
    if (parsed.GetOrganisationID() != 42)
        return fail("organisation id roundtrip failed");
    if (parsed.GetOrganisationName() != QStringLiteral("ООО Тест"))
        return fail("organisation name roundtrip failed");
    if (parsed.GetHWID() != QStringLiteral("0123456789abcdef0123456789abcdef01234567"))
        return fail("HWID roundtrip failed");
    if (parsed.GetExpireDate() != QStringLiteral("31-12-2028"))
        return fail("expire date roundtrip failed");

    QJsonObject invalidJson{
        {"version", 3},
        {"caps", static_cast<int>(mask | (1u << 20))},
        {"hwid", QStringLiteral("0123456789abcdef0123456789abcdef01234567")},
        {"orgname", QStringLiteral("ООО Тест")},
        {"expiredate", QStringLiteral("31-12-2028")},
        {"orgid", 42},
    };

    QString invalidEncoded;
    QString invalidBuildError;
    if (!app::keygen::KeyCryptor::encryptData(
            QString::fromUtf8(QJsonDocument(invalidJson).toJson(QJsonDocument::Compact)),
            config.privateKey,
            &invalidEncoded,
            &invalidBuildError))
    {
        return fail("failed to build intentionally invalid key payload");
    }

    QString invalidParseError;
    if (parsed.ParseKey(invalidEncoded, config, &invalidParseError))
        return fail("ParseKey accepted unsupported capability bits");
    if (invalidParseError.isEmpty())
        return fail("ParseKey must report an error for unsupported capability bits");

    return 0;
}
