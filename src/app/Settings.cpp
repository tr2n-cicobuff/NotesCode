#include "Settings.h"

#include <QUuid>

namespace {
const char *const kVaultPath = "vault/path";
const char *const kDarkTheme = "ui/darkTheme";
const char *const kWindowGeometry = "ui/windowGeometry";
const char *const kSplitterState = "ui/splitterState";
const char *const kSplitEditor = "ui/splitEditor";
const char *const kPaneSplitterState = "ui/paneSplitterState";
}

QString Settings::vaultPath() const
{

    return m_settings.value(kVaultPath, QString()).toString();
}

void Settings::setVaultPath(const QString &path)
{
    m_settings.setValue(kVaultPath, path);
}

bool Settings::darkTheme() const
{
    return m_settings.value(kDarkTheme, false).toBool();
}

void Settings::setDarkTheme(bool enabled)
{
    m_settings.setValue(kDarkTheme, enabled);
}

QByteArray Settings::windowGeometry() const
{
    return m_settings.value(kWindowGeometry).toByteArray();
}

void Settings::setWindowGeometry(const QByteArray &geometry)
{
    m_settings.setValue(kWindowGeometry, geometry);
}

QByteArray Settings::splitterState() const
{
    return m_settings.value(kSplitterState).toByteArray();
}

void Settings::setSplitterState(const QByteArray &state)
{
    m_settings.setValue(kSplitterState, state);
}

bool Settings::splitEditor() const
{
    return m_settings.value(kSplitEditor, false).toBool();
}

void Settings::setSplitEditor(bool enabled)
{
    m_settings.setValue(kSplitEditor, enabled);
}

QByteArray Settings::paneSplitterState() const
{
    return m_settings.value(kPaneSplitterState).toByteArray();
}

void Settings::setPaneSplitterState(const QByteArray &state)
{
    m_settings.setValue(kPaneSplitterState, state);
}

QString Settings::toolPath(const QString &tool) const
{
    return m_settings.value(QStringLiteral("tools/") + tool).toString();
}

void Settings::setToolPath(const QString &tool, const QString &path)
{
    m_settings.setValue(QStringLiteral("tools/") + tool, path);
}

QString Settings::githubRepo() const
{
    return m_settings.value(QStringLiteral("github/repo")).toString();
}

void Settings::setGithubRepo(const QString &repo)
{
    m_settings.setValue(QStringLiteral("github/repo"), repo);
}

QString Settings::githubBranch() const
{
    return m_settings.value(QStringLiteral("github/branch")).toString();
}

void Settings::setGithubBranch(const QString &branch)
{
    m_settings.setValue(QStringLiteral("github/branch"), branch);
}

QString Settings::githubToken() const
{
    return m_settings.value(QStringLiteral("github/token")).toString();
}

void Settings::setGithubToken(const QString &token)
{
    m_settings.setValue(QStringLiteral("github/token"), token);
}

QString Settings::termuxToken()
{
    QString token = m_settings.value(QStringLiteral("termux/token")).toString();
    if (token.isEmpty()) {

        token = QUuid::createUuid().toString(QUuid::Id128);
        m_settings.setValue(QStringLiteral("termux/token"), token);
    }
    return token;
}

QString Settings::sessionVault() const
{
    return m_settings.value(QStringLiteral("session/vault")).toString();
}

QStringList Settings::sessionFiles(int pane) const
{
    return m_settings.value(QStringLiteral("session/files%1").arg(pane)).toStringList();
}

int Settings::sessionCurrent(int pane) const
{
    return m_settings.value(QStringLiteral("session/current%1").arg(pane), -1).toInt();
}

void Settings::setSession(const QString &vault, int pane, const QStringList &files, int current)
{
    m_settings.setValue(QStringLiteral("session/vault"), vault);
    m_settings.setValue(QStringLiteral("session/files%1").arg(pane), files);
    m_settings.setValue(QStringLiteral("session/current%1").arg(pane), current);
}
