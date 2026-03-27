#ifndef REQUESTER_H
#define REQUESTER_H

#include <QBuffer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QObject>
#include <functional>

namespace app::keygen
{
struct RequesterSettings
{
    QString host;
    int port = 443;
    bool useHttps = true;
    QString token;
};

class Requester : public QObject
{
public:
    using HandleFunc = std::function<void(const QJsonObject&)>;

    enum class Type
    {
        Post,
        Get,
        Patch,
        Delete
    };

    static const QString KeyNetworkReplyError;
    static const QString KeyContentNotFound;

    explicit Requester(QObject* parent = nullptr);

    void setConnectionSettings(const RequesterSettings& value);
    bool isConfigured() const;

    void sendRequest(const QString& apiPath,
                     const HandleFunc& onSuccess,
                     const HandleFunc& onError,
                     Type type = Type::Get,
                     const QVariantMap& data = QVariantMap());

private:
    static QByteArray variantMapToJson(const QVariantMap& data);

    QNetworkRequest createRequest(const QString& apiPath) const;
    QNetworkReply* sendCustomRequest(QNetworkRequest& request,
                                     const QByteArray& method,
                                     const QVariantMap& data);
    static QJsonObject parseReply(QNetworkReply* reply);
    static bool isSuccessfulReply(QNetworkReply* reply);
    static void enrichNetworkErrors(QNetworkReply* reply, QJsonObject& obj);
    static QString httpStatusText(int code);

    RequesterSettings settings_;
    QNetworkAccessManager* manager_ = nullptr;
};
} // namespace app::keygen

#endif // REQUESTER_H
