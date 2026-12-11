#pragma once

#include <QObject>
#include <QString>

class Vault : public QObject
{
    Q_OBJECT

public:

    struct Result {
        bool ok = false;
        QString error;
        QString path;

        static Result success(const QString &path) { return {true, QString(), path}; }
        static Result failure(const QString &error) { return {false, error, QString()}; }
    };

    explicit Vault(QObject *parent = nullptr);

    void setRoot(const QString &path);
    QString root() const { return m_root; }

    bool isValid() const;

    Result createNote(const QString &parentDir, const QString &name);
    Result createFolder(const QString &parentDir, const QString &name);
    Result rename(const QString &path, const QString &newName);

    Result moveToTrash(const QString &path);

    Result importPath(const QString &sourcePath, const QString &destDir);

    static void removeEmptyParents(const QString &filePath, const QString &root);

    static bool isValidName(const QString &name, QString *reason = nullptr);

    static Qt::CaseSensitivity pathCase();

signals:

    void rootChanged(const QString &root);

private:

    bool isInside(const QString &path, bool allowRoot) const;

    Result prepareNewPath(const QString &parentDir, const QString &name) const;

    QString m_root;
};
