#include "sync/SyncDialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "app/Platform.h"

SyncDialog::SyncDialog(SyncEngine *engine, const QString &repo, const QString &branch, const QString &token,
                       QWidget *parent)
    : QDialog(parent)
    , m_engine(engine)
{
    setWindowTitle(tr("GitHub settings"));
    setMinimumWidth(Platform::compactLayout() ? 0 : 460);

    m_repo = new QLineEdit(repo, this);
    m_repo->setPlaceholderText(tr("owner/name, for example anna/notes"));
    m_branch = new QLineEdit(branch, this);
    m_branch->setPlaceholderText(tr("empty = the default branch"));
    m_token = new QLineEdit(token, this);
    m_token->setEchoMode(QLineEdit::Password);
    m_token->setPlaceholderText(tr("personal access token"));

    auto *form = new QFormLayout;
    form->addRow(tr("Repository:"), m_repo);
    form->addRow(tr("Branch:"), m_branch);
    form->addRow(tr("Token:"), m_token);

    auto *hint = new QLabel(tr("Create a fine-grained token on GitHub (Settings > Developer settings) "
                               "for this one repository with Contents: Read and write. "
                               "The token is stored in the app settings file on this computer."),
                            this);
    hint->setWordWrap(true);
    hint->setEnabled(false);

    m_testButton = new QPushButton(tr("Test connection"), this);
    m_status = new QLabel(this);
    m_status->setWordWrap(true);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_testButton, &QPushButton::clicked, this, &SyncDialog::testConnection);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(hint);
    layout->addWidget(m_testButton, 0, Qt::AlignLeft);
    layout->addWidget(m_status);
    layout->addWidget(buttons);
}

QString SyncDialog::repo() const
{
    return m_repo->text().trimmed();
}

QString SyncDialog::branch() const
{
    return m_branch->text().trimmed();
}

QString SyncDialog::token() const
{
    return m_token->text().trimmed();
}

void SyncDialog::testConnection()
{
    SyncEngine::Config config;
    config.repo = repo();
    config.branch = branch();
    config.token = token();

    m_testButton->setEnabled(false);
    m_status->setText(tr("Checking..."));

    connect(m_engine, &SyncEngine::connectionChecked, this, [this](bool ok, const QString &text) {
        m_testButton->setEnabled(true);
        m_status->setText((ok ? QStringLiteral("OK. ") : tr("Failed. ")) + text);
    }, Qt::SingleShotConnection);
    m_engine->checkConnection(config);
}
