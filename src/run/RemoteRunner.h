#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QStringDecoder>

#include "run/RunnerBase.h"

class QTcpSocket;

class RemoteRunner : public RunnerBase
{
    Q_OBJECT

public:
    explicit RemoteRunner(QObject *parent = nullptr);
    ~RemoteRunner() override;

    static constexpr quint16 kPort = 8765;

    static QString languageFor(const QString &filePath);

    void start(const QString &filePath, const QString &token);

    bool isRunning() const override { return m_running; }
    void stop() override;
    void sendInput(const QString &line) override;
    void closeInput() override;

private:
    void send(const QJsonObject &message);
    void onConnected();
    void onReadyRead();
    void onSocketError();
    void onDisconnected();
    void handleMessage(const QJsonObject &message);
    void emitOutput(const QString &text, bool isError);
    void finishRun(bool success);

    QTcpSocket *m_socket = nullptr;
    QByteArray m_firstMessage;
    bool m_running = false;
    bool m_stopRequested = false;
    bool m_limitReached = false;
    bool m_gotDone = false;
    qint64 m_outputBytes = 0;
    int m_runId = 0;
};
