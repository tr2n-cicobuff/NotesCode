#include "Runner.h"

#include <QDir>
#include <QProcessEnvironment>

#ifdef Q_OS_UNIX
#include <csignal>
#include <sys/types.h>
#include <unistd.h>
#endif

Runner::Runner(QObject *parent)
    : RunnerBase(parent)
    , m_process(new QProcess(this))
{
    connect(m_process, &QProcess::readyReadStandardOutput, this, &Runner::onReadyReadStdout);
    connect(m_process, &QProcess::readyReadStandardError, this, &Runner::onReadyReadStderr);
    connect(m_process, &QProcess::finished, this, &Runner::onProcessFinished);
    connect(m_process, &QProcess::errorOccurred, this, &Runner::onProcessError);
}

Runner::~Runner()
{

    if (m_process->state() != QProcess::NotRunning) {
        killProcessTree();
        m_process->kill();
        m_process->waitForFinished(2000);
    }
}

QString Runner::newBuildDir()
{
    m_buildDir = std::make_unique<QTemporaryDir>();
    return m_buildDir->path();
}

void Runner::start(const RunPlan::Plan &plan, const QString &workingDir)
{
    if (m_running || !plan.ok() || plan.steps.isEmpty()) {
        return;
    }
    m_steps = plan.steps;
    m_workingDir = workingDir;
    m_stepIndex = 0;
    m_stopRequested = false;
    m_limitReached = false;
    m_outputBytes = 0;
    m_running = true;
    m_timer.start();
    emit runningChanged(true);
    startNextStep();
}

void Runner::startNextStep()
{
    const RunPlan::Step &step = m_steps.at(m_stepIndex);

    m_stdoutDecoder = QStringDecoder(QStringDecoder::Utf8);
    m_stderrDecoder = QStringDecoder(QStringDecoder::Utf8);

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();

    if (!step.pathPrefix.isEmpty()) {
        const QString separator = QDir::listSeparator();
        env.insert(QStringLiteral("PATH"),
                   QDir::toNativeSeparators(step.pathPrefix) + separator + env.value(QStringLiteral("PATH")));
    }

    env.insert(QStringLiteral("PYTHONUTF8"), QStringLiteral("1"));
    env.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
    env.insert(QStringLiteral("PYTHONUNBUFFERED"), QStringLiteral("1"));
    m_process->setProcessEnvironment(env);
    m_process->setWorkingDirectory(m_workingDir);

    QStringList shown;
    shown << QDir::toNativeSeparators(step.program);
    shown << step.args;
    emit info(QStringLiteral("$ ") + shown.join(QLatin1Char(' ')));

#ifdef Q_OS_UNIX

    m_process->setChildProcessModifier([] { ::setsid(); });
#endif
    m_process->start(step.program, step.args);
}

void Runner::killProcessTree()
{
    const qint64 pid = m_process->processId();
    if (pid <= 0) {
        return;
    }
#ifdef Q_OS_WIN

    QProcess killer;
    killer.setProgram(QStringLiteral("taskkill"));
    killer.setArguments({QStringLiteral("/PID"), QString::number(pid), QStringLiteral("/T"), QStringLiteral("/F")});
    killer.setStandardOutputFile(QProcess::nullDevice());
    killer.setStandardErrorFile(QProcess::nullDevice());
    killer.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *args) {
        args->flags |= 0x08000000;
    });
    killer.start();
    killer.waitForFinished(3000);
#else

    ::kill(-static_cast<pid_t>(pid), SIGKILL);
#endif
}

void Runner::stop()
{
    if (!m_running) {
        return;
    }
    m_stopRequested = true;
    if (m_process->state() != QProcess::NotRunning) {
        killProcessTree();
        m_process->kill();
    } else {
        finishRun(false);
    }
}

void Runner::sendInput(const QString &line)
{
    if (m_running && m_process->state() == QProcess::Running) {
        m_process->write(line.toUtf8() + '\n');
    }
}

void Runner::closeInput()
{
    if (m_running && m_process->state() == QProcess::Running) {
        m_process->closeWriteChannel();
    }
}

void Runner::onReadyReadStdout()
{
    emitOutput(m_process->readAllStandardOutput(), m_stdoutDecoder, false);
}

void Runner::onReadyReadStderr()
{
    emitOutput(m_process->readAllStandardError(), m_stderrDecoder, true);
}

void Runner::emitOutput(const QByteArray &bytes, QStringDecoder &decoder, bool isError)
{

    if (m_limitReached || m_stopRequested || bytes.isEmpty()) {
        return;
    }
    QByteArray chunk = bytes;
    const qint64 room = kMaxOutputBytes - m_outputBytes;
    bool overflow = false;
    if (chunk.size() > room) {
        chunk.truncate(static_cast<int>(room));
        overflow = true;
    }
    m_outputBytes += chunk.size();

    QString text = decoder(chunk);

    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.remove(QLatin1Char('\r'));
    if (!text.isEmpty()) {
        emit output(text, isError);
    }

    if (overflow) {
        m_limitReached = true;
        emit info(tr("Output limit reached (%1 MB). The program was stopped.").arg(kMaxOutputBytes / (1024 * 1024)));
        m_stopRequested = true;
        killProcessTree();
        m_process->kill();
    }
}

void Runner::onProcessFinished(int exitCode, QProcess::ExitStatus status)
{
    if (!m_running) {
        return;
    }

    onReadyReadStdout();
    onReadyReadStderr();

    const double seconds = m_timer.elapsed() / 1000.0;
    const RunPlan::Step &step = m_steps.at(m_stepIndex);

    if (m_stopRequested) {
        emit info(m_limitReached ? tr("Stopped.") : tr("Stopped by user (%1 s).").arg(seconds, 0, 'f', 2));
        finishRun(false);
        return;
    }
    if (status == QProcess::CrashExit) {
        emit info(tr("The program crashed (%1 s).").arg(seconds, 0, 'f', 2));
        finishRun(false);
        return;
    }
    if (exitCode != 0) {
        if (step.isBuild) {
            emit info(tr("Build failed with exit code %1.").arg(exitCode));
        } else {
            emit info(tr("Process finished with exit code %1 (%2 s).").arg(exitCode).arg(seconds, 0, 'f', 2));
        }
        finishRun(false);
        return;
    }
    if (step.isBuild) {
        emit info(tr("Build succeeded."));
    }
    ++m_stepIndex;
    if (m_stepIndex < m_steps.size()) {
        startNextStep();
        return;
    }
    emit info(tr("Process finished with exit code 0 (%1 s).").arg(seconds, 0, 'f', 2));
    finishRun(true);
}

void Runner::onProcessError(QProcess::ProcessError error)
{

    if (error != QProcess::FailedToStart || !m_running) {
        return;
    }
    emit info(tr("Could not start \"%1\": %2").arg(m_steps.at(m_stepIndex).program, m_process->errorString()));
    finishRun(false);
}

void Runner::finishRun(bool success)
{
    if (!m_running) {
        return;
    }
    m_running = false;
    emit runningChanged(false);
    emit finished(success);
}
