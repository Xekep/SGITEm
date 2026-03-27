#ifndef TOKENADMINCLIENT_H
#define TOKENADMINCLIENT_H

#include <functional>
#include <vector>

#include <QObject>
#include <QString>

#include "requester.h"

namespace app::keygen
{
struct ApiTokenInfo
{
    int id = 0;
    QString label;
    QString scopes;
    QString comment;
    QString createdAt;
    QString lastUsedAt;
    QString createdBy;
    bool active = false;
};

struct TokenListResult
{
    int currentActorId = 0;
    std::vector<ApiTokenInfo> tokens;
};

struct CreatedTokenInfo
{
    int id = 0;
    QString label;
    QString scopes;
    QString plainToken;
};

class TokenAdminClient : public QObject
{
public:
    using ErrorCallback = std::function<void(const QString&)>;
    using TokensCallback = std::function<void(const TokenListResult&)>;
    using CreateCallback = std::function<void(const CreatedTokenInfo&)>;
    using SuccessCallback = std::function<void()>;

    explicit TokenAdminClient(const RequesterSettings& settings, QObject* parent = nullptr);

    void readTokens(const TokensCallback& onSuccess, const ErrorCallback& onError);
    void createToken(const QString& label,
                     const QStringList& scopes,
                     const QString& comment,
                     const CreateCallback& onSuccess,
                     const ErrorCallback& onError);
    void setTokenActive(int tokenId, bool active, const SuccessCallback& onSuccess, const ErrorCallback& onError);

private:
    static QString extractError(const QJsonObject& obj);

    Requester requester_;
};
} // namespace app::keygen

#endif // TOKENADMINCLIENT_H
