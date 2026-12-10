#include "TermuxDialog.h"

#include <QClipboard>
#include <QFile>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QTcpSocket>
#include <QTimer>
#include <QVBoxLayout>

#include "run/RemoteRunner.h"

TermuxDialog::TermuxDialog(const QString &token, QWidget *parent)
    : QDialog(parent)
    , m_token(token)
{
    setWindowTitle(tr("Set up Termux"));
    setMinimumWidth(0);

    auto *layout = new QVBoxLayout(this);

    auto *steps = new QLabel(
        tr("<p>Code runs in <b>Termux</b>, a terminal app for Android that has Python, clang and Java. "
           "You need to do this once:</p>"
           "<ol>"
           "<li>Install Termux from <b>F-Droid</b> (the Google Play version is outdated) and open it.</li>"
           "<li>Tap <b>Copy setup command</b> below, then paste it into Termux (long press) and press Enter. "
           "It installs the tools (a few minutes) and saves the helper script.</li>"
           "<li>Tap <b>Copy start command</b>, paste it into Termux and press Enter. "
           "Leave Termux running in the background.</li>"
           "<li>Tap <b>Test connection</b> here. Then open a code file and press Run.</li>"
           "</ol>"
           "<p>Note: the program runs in a temporary folder, so files it creates are not kept.</p>"));
    steps->setWordWrap(true);
    steps->setTextFormat(Qt::RichText);
    layout->addWidget(steps);

    auto *setup = new QPushButton(tr("Copy setup command"));
    connect(setup, &QPushButton::clicked, this, [this] {
        QGuiApplication::clipboard()->setText(setupCommand());
        m_status->setText(tr("Setup command copied. Paste it into Termux."));
    });
    layout->addWidget(setup);

    auto *start = new QPushButton(tr("Copy start command"));
    connect(start, &QPushButton::clicked, this, [this] {
        QGuiApplication::clipboard()->setText(startCommand(m_token));
        m_status->setText(tr("Start command copied. Paste it into Termux."));
    });
    layout->addWidget(start);

    auto *test = new QPushButton(tr("Test connection"));
    connect(test, &QPushButton::clicked, this, &TermuxDialog::testConnection);
    layout->addWidget(test);

    m_status = new QLabel;
    m_status->setWordWrap(true);
    layout->addWidget(m_status);

    auto *close = new QPushButton(tr("Close"));
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    layout->addWidget(close);
}

QString TermuxDialog::setupCommand()
{
    QFile script(QStringLiteral(":/termux/notescode-runner.py"));
    script.open(QIODevice::ReadOnly);
    QString source = QString::fromUtf8(script.readAll());
    if (!source.endsWith(QLatin1Char('\n'))) {
        source += QLatin1Char('\n');
    }

    return QStringLiteral("pkg install -y python clang openjdk-17 && cat > ~/notescode-runner.py <<'NOTESCODE_EOF'\n")
           + source + QStringLiteral("NOTESCODE_EOF\n");
}

QString TermuxDialog::startCommand(const QString &token)
{
    return QStringLiteral("python ~/notescode-runner.py ") + token + QLatin1Char('\n');
}

void TermuxDialog::testConnection()
{
    m_status->setText(tr("Connecting..."));
    auto *socket = new QTcpSocket(this);

    connect(socket, &QTcpSocket::connected, socket, [this, socket] {
        QJsonObject ping{{QStringLiteral("type"), QStringLiteral("ping")}, {QStringLiteral("token"), m_token}};
        socket->write(QJsonDocument(ping).toJson(QJsonDocument::Compact) + '\n');
    });
    connect(socket, &QTcpSocket::readyRead, socket, [this, socket] {
        const QJsonObject answer = QJsonDocument::fromJson(socket->readLine()).object();
        const QString type = answer.value(QStringLiteral("type")).toString();
        m_status->setText(type == QLatin1String("pong")
                              ? tr("OK. The helper is running and the token matches.")
                              : tr("The helper answered, but the token is wrong. Copy the start command again."));
        socket->abort();
        socket->deleteLater();
    });
    connect(socket, &QTcpSocket::errorOccurred, socket, [this, socket] {
        m_status->setText(tr("Cannot connect. Is the helper running in Termux? (%1)").arg(socket->errorString()));
        socket->deleteLater();
    });
    QTimer::singleShot(4000, socket, [this, socket] {
        if (socket->state() != QAbstractSocket::ConnectedState) {
            m_status->setText(tr("The helper does not answer."));
            socket->abort();
            socket->deleteLater();
        }
    });
    socket->connectToHost(QStringLiteral("127.0.0.1"), RemoteRunner::kPort);
}
