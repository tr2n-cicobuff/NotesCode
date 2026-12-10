#include "RemoteRunner.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QTcpSocket>
#include <QTimer>

namespace {
const char *const kHost = "127.0.0.1";
}

RemoteRunner::RemoteRunner(QObject *parent)
    : RunnerBase(parent)
{
}

RemoteRunner::~RemoteRunner()
{
    if (m_socket) {

        m_socket->abort();
    }
}

QString RemoteRunner::languageFor(const QString &filePath)
{
    const QString suffix = QFileInfo(filePath).suffix().toLower();
    if (suffix == QLatin1String("py") || suffix == QLatin1String("pyw")) {
        return QStringLiteral("py");
    }
    if (suffix == QLatin1String("c")) {
        return QStringLiteral("c");
    }
    if (suffix == QLatin1String("cpp") || suffix == QLatin1String("cc") || suffix == QLatin1String("cxx")) {
        return QStringLiteral("cpp");
    }
    if (suffix == QLatin1String("java")) {
        return QStringLiteral("java");
    }
    return QString();
}

void RemoteRunner::start(const QString &filePath, const QString &token)
{
    if (m_running) {
        return;
    }
    const QString language = languageFor(filePath);

    QFile file(filePath);
    const bool readable = !language.isEmpty() && file.open(QIODevice::ReadOnly);

    ++m_runId;
    m_running = true;
    m_stopRequested = false;
    m_limitReached = false;
    m_gotDone = false;
    m_outputBytes = 0;
    emit runningChanged(true);

    if (!readable) {
        const int id = m_runId;

        QTimer::singleShot(0, this, [this, id, language] {
            if (id != m_runId) {
                return;
            }
            emit info(language.isEmpty() ? tr("Don't know how to run this kind of file. Supported: C, C++, Python, Java.")
                                         : tr("Could not read the file."));
            finishRun(false);
        });
        return;
    }

    QJsonObject message;
    message[QStringLiteral("type")] = QStringLiteral("run");
    message[QStringLiteral("token")] = token;
    message[QStringLiteral("lang")] = language;
    message[QStringLiteral("name")] = QFileInfo(filePath).fileName();
    message[QStringLiteral("source")] = QString::fromUtf8(file.readAll());
    m_firstMessage = QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n';

    m_socket = new QTcpSocket(this);
    connect(m_socket, &QTcpSocket::connected, this, &RemoteRunner::onConnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &RemoteRunner::onReadyRead);
    connect(m_socket, &QTcpSocket::errorOccurred, this, &RemoteRunner::onSocketError);
    connect(m_socket, &QTcpSocket::disconnected, this, &RemoteRunner::onDisconnected);
    m_socket->connectToHost(QString::fromLatin1(kHost), kPort);

    const int id = m_runId;
    QTimer::singleShot(4000, this, [this, id] {
        if (id == m_runId && m_running && m_socket && m_socket->state() != QAbstractSocket::ConnectedState) {
            m_socket->abort();
            emit info(tr("The Termux helper does not answer."));
            finishRun(false);
        }
    });
}

void RemoteRunner::send(const QJsonObject &message)
{
    if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState) {
        m_socket->write(QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n');
    }
}

void RemoteRunner::onConnected()
{
    m_socket->write(m_firstMessage);
    m_firstMessage.clear();
}

void RemoteRunner::onReadyRead()
{

    while (m_socket && m_socket->canReadLine()) {
        const QJsonDocument document = QJsonDocument::fromJson(m_socket->readLine());
        if (document.isObject()) {
            handleMessage(document.object());
        }
    }
}

void RemoteRunner::handleMessage(const QJsonObject &message)
{
    const QString type = message.value(QStringLiteral("type")).toString();
    if (type == QLatin1String("out")) {
        emitOutput(message.value(QStringLiteral("text")).toString(), message.value(QStringLiteral("error")).toBool());
    } else if (type == QLatin1String("info")) {
        emit info(message.value(QStringLiteral("text")).toString());
    } else if (type == QLatin1String("done")) {
        m_gotDone = true;
        finishRun(message.value(QStringLiteral("success")).toBool());
    }
}

void RemoteRunner::emitOutput(const QString &incoming, bool isError)
{
    if (m_limitReached || m_stopRequested || incoming.isEmpty()) {
        return;
    }
    QString text = incoming;
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.remove(QLatin1Char('\r'));

    m_outputBytes += text.toUtf8().size();
    if (!text.isEmpty()) {
        emit output(text, isError);
    }
    if (m_outputBytes > kMaxOutputBytes) {
        m_limitReached = true;
        emit info(tr("Output limit reached (%1 MB). The program was stopped.").arg(kMaxOutputBytes / (1024 * 1024)));
        stop();
    }
}

void RemoteRunner::onSocketError()
{
    if (!m_running || m_gotDone) {
        return;
    }
    if (m_socket->error() == QAbstractSocket::ConnectionRefusedError) {
        emit info(tr("Cannot connect to the Termux helper. Start it in Termux (menu Run > Set up Termux...)."));
    } else {
        emit info(tr("Connection to Termux failed: %1").arg(m_socket->errorString()));
    }
    finishRun(false);
}

void RemoteRunner::onDisconnected()
{

    if (m_running && !m_gotDone) {
        emit info(tr("Connection to Termux was lost."));
        finishRun(false);
    }
}

void RemoteRunner::stop()
{
    if (!m_running || m_stopRequested) {
        return;
    }
    m_stopRequested = true;
    send({{QStringLiteral("type"), QStringLiteral("stop")}});

    const int id = m_runId;
    QTimer::singleShot(3000, this, [this, id] {
        if (id == m_runId && m_running) {
            emit info(tr("Stopped."));
            finishRun(false);
        }
    });
}

void RemoteRunner::sendInput(const QString &line)
{
    if (m_running) {
        send({{QStringLiteral("type"), QStringLiteral("input")}, {QStringLiteral("text"), line + QLatin1Char('\n')}});
    }
}

void RemoteRunner::closeInput()
{
    if (m_running) {
        send({{QStringLiteral("type"), QStringLiteral("eof")}});
    }
}

void RemoteRunner::finishRun(bool success)
{
    if (!m_running) {
        return;
    }
    m_running = false;
    if (m_socket) {

        m_socket->disconnect(this);
        m_socket->abort();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
    emit runningChanged(false);
    emit finished(success);
}
