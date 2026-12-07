#include "sync/GitHubClient.h"

#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

GitHubClient::GitHubClient(QObject *parent)
    : QObject(parent)
    , m_net(new QNetworkAccessManager(this))
    , m_baseUrl(QStringLiteral("https://api.github.com"))
{
}

GitHubClient::~GitHubClient()
{
    abortAll();
}

void GitHubClient::configure(const QString &baseUrl, const QString &token)
{
    m_baseUrl = baseUrl;
    while (m_baseUrl.endsWith(QLatin1Char('/'))) {
        m_baseUrl.chop(1);
    }
    m_token = token;
}

void GitHubClient::get(const QString &path, Callback callback)
{
    send("GET", path, nullptr, std::move(callback));
}

void GitHubClient::post(const QString &path, const QJsonObject &body, Callback callback)
{
    send("POST", path, &body, std::move(callback));
}

void GitHubClient::patch(const QString &path, const QJsonObject &body, Callback callback)
{
    send("PATCH", path, &body, std::move(callback));
}

void GitHubClient::put(const QString &path, const QJsonObject &body, Callback callback)
{
    send("PUT", path, &body, std::move(callback));
}

void GitHubClient::abortAll()
{
    const QSet<QNetworkReply *> replies = m_pending;
    m_pending.clear();
    for (QNetworkReply *reply : replies) {

        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
}

QString GitHubClient::encodePath(const QString &path)
{
    QStringList parts = path.split(QLatin1Char('/'));
    for (QString &part : parts) {
        part = QString::fromLatin1(QUrl::toPercentEncoding(part));
    }
    return parts.join(QLatin1Char('/'));
}

void GitHubClient::send(const QByteArray &verb, const QString &path, const QJsonObject *body, Callback callback)
{
    QNetworkRequest request(QUrl(m_baseUrl + path));
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setRawHeader("X-GitHub-Api-Version", "2022-11-28");
    request.setRawHeader("User-Agent", "NotesCode");
    if (!m_token.isEmpty()) {
        request.setRawHeader("Authorization", "Bearer " + m_token.toUtf8());
    }
    request.setTransferTimeout(30000);

    QByteArray payload;
    if (body) {
        payload = QJsonDocument(*body).toJson(QJsonDocument::Compact);
        request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    }

    QNetworkReply *reply = verb == "GET" ? m_net->get(request) : m_net->sendCustomRequest(request, verb, payload);
    m_pending.insert(reply);

    connect(reply, &QNetworkReply::finished, this, [this, reply, callback = std::move(callback)]() {
        m_pending.remove(reply);
        reply->deleteLater();

        Response response;
        response.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray data = reply->readAll();
        QJsonParseError parseError;
        response.json = QJsonDocument::fromJson(data, &parseError);

        const bool httpOk = response.status >= 200 && response.status < 300;
        if (!httpOk) {
            response.error = describeError(response.status, response.json,
                                           response.status == 0 ? reply->errorString() : QString());
        } else if (parseError.error != QJsonParseError::NoError && !data.isEmpty()) {
            response.error = tr("GitHub returned an unexpected answer.");
        }
        callback(response);
    });
}

QString GitHubClient::describeError(int status, const QJsonDocument &json, const QString &networkError)
{
    const QString message = json.object().value(QStringLiteral("message")).toString();
    switch (status) {
    case 0:
        return tr("Could not reach GitHub: %1").arg(networkError);
    case 401:
        return tr("GitHub did not accept the token (401). Check that it is correct and has not expired.");
    case 403:
        return tr("GitHub refused the request (403): %1\nCheck the token permissions (Contents: read and write).")
            .arg(message);
    case 404:
        return tr("Not found (404). Check the repository name and that the token has access to this repository.");
    default:
        return tr("GitHub error %1: %2").arg(status).arg(message);
    }
}
