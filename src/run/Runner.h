#pragma once

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QProcess>
#include <QStringDecoder>
#include <QTemporaryDir>

#include <memory>

#include "run/RunPlan.h"

class Runner : public QObject
{
    Q_OBJECT

public:
    explicit Runner(QObject *parent = nullptr);
    ~Runner() override;

    bool isRunning() const { return m_running; }

    QString newBuildDir();

    void start(const RunPlan::Plan &plan, const QString &workingDir);

    void stop();

    void sendInput(const QString &line);

    void closeInput();

    static constexpr qint64 kMaxOutputBytes = 1024 * 1024;

signals:

    void output(const QString &text, bool isError);

    void info(const QString &text);
    void runningChanged(bool running);

    void finished(bool success);

private:
    void startNextStep();
    void onReadyReadStdout();
    void onReadyReadStderr();
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);
    void onProcessError(QProcess::ProcessError error);
    void emitOutput(const QByteArray &bytes, QStringDecoder &decoder, bool isError);
    void finishRun(bool success);

    void killProcessTree();

    QProcess *m_process = nullptr;
    std::unique_ptr<QTemporaryDir> m_buildDir;
    QList<RunPlan::Step> m_steps;
    QString m_workingDir;
    int m_stepIndex = 0;
    bool m_running = false;
    bool m_stopRequested = false;
    bool m_limitReached = false;
    qint64 m_outputBytes = 0;
    QElapsedTimer m_timer;

    QStringDecoder m_stdoutDecoder{QStringDecoder::Utf8};
    QStringDecoder m_stderrDecoder{QStringDecoder::Utf8};
};
