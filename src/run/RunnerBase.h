#pragma once

#include <QObject>

class RunnerBase : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    virtual bool isRunning() const = 0;

    virtual void stop() = 0;

    virtual void sendInput(const QString &line) = 0;

    virtual void closeInput() = 0;

    static constexpr qint64 kMaxOutputBytes = 1024 * 1024;

signals:

    void output(const QString &text, bool isError);

    void info(const QString &text);
    void runningChanged(bool running);

    void finished(bool success);
};
