#pragma once

#include <QByteArray>
#include <QSettings>
#include <QString>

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

private:

    QSettings m_settings;
};
