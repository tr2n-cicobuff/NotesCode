#pragma once

#include <QByteArray>
#include <QSettings>
#include <QString>
#include <QStringList>

class Settings
{
public:
    Settings() = default;

    QString vaultPath() const;
    void setVaultPath(const QString &path);

    bool darkTheme() const;
    void setDarkTheme(bool enabled);

    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &geometry);

    QByteArray splitterState() const;
    void setSplitterState(const QByteArray &state);

    bool splitEditor() const;
    void setSplitEditor(bool enabled);
    QByteArray paneSplitterState() const;
    void setPaneSplitterState(const QByteArray &state);

    QString toolPath(const QString &tool) const;
    void setToolPath(const QString &tool, const QString &path);

    QString githubRepo() const;
    void setGithubRepo(const QString &repo);
    QString githubBranch() const;
    void setGithubBranch(const QString &branch);
    QString githubToken() const;
    void setGithubToken(const QString &token);

    QString sessionVault() const;
    QStringList sessionFiles(int pane) const;
    int sessionCurrent(int pane) const;
    void setSession(const QString &vault, int pane, const QStringList &files, int current);

    QString termuxToken();

private:

    QSettings m_settings;
};
