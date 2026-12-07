#pragma once

#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QString>

#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

class GitHubClient : public QObject
{
    Q_OBJECT

public:
    struct Response {
        int status = 0;
        QJsonDocument json;
        QString error;
        bool ok() const { return error.isEmpty(); }
    };
    using Callback = std::function<void(const Response &)>;

    explicit GitHubClient(QObject *parent = nullptr);
    ~GitHubClient() override;

    void configure(const QString &baseUrl, const QString &token);

    void get(const QString &path, Callback callback);
    void post(const QString &path, const QJsonObject &body, Callback callback);
    void patch(const QString &path, const QJsonObject &body, Callback callback);
    void put(const QString &path, const QJsonObject &body, Callback callback);

    void abortAll();

    static QString encodePath(const QString &path);

private:
    void send(const QByteArray &verb, const QString &path, const QJsonObject *body, Callback callback);
    static QString describeError(int status, const QJsonDocument &json, const QString &networkError);

    QNetworkAccessManager *m_net = nullptr;
    QString m_baseUrl;
    QString m_token;
    QSet<QNetworkReply *> m_pending;
};
