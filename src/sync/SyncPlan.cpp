#include "sync/SyncPlan.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>

namespace SyncPlan {

bool isSyncablePath(const QString &relativePath)
{
    static const QSet<QString> excluded = {
        QStringLiteral(".trash"), QStringLiteral(".git"), QStringLiteral(".sync"),
        QStringLiteral(".obsidian"), QStringLiteral("node_modules"), QStringLiteral("__pycache__")};

    if (relativePath.isEmpty()) {
        return false;
    }
    const QStringList parts = relativePath.split(QLatin1Char('/'));
    for (const QString &part : parts) {

        if (part.isEmpty() || part == QLatin1String("..") || part == QLatin1String(".")) {
            return false;
        }
        if (excluded.contains(part)) {
            return false;
        }
    }
    return true;
}

QString gitBlobSha(const QByteArray &content)
{
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(QByteArray("blob ") + QByteArray::number(content.size()) + '\0');
    hash.addData(content);
    return QString::fromLatin1(hash.result().toHex());
}

QList<Item> make(const ShaMap &local, const ShaMap &remote, const ShaMap &state)
{

    QSet<QString> all;
    for (auto it = local.cbegin(); it != local.cend(); ++it) {
        all.insert(it.key());
    }
    for (auto it = remote.cbegin(); it != remote.cend(); ++it) {
        all.insert(it.key());
    }
    for (auto it = state.cbegin(); it != state.cend(); ++it) {
        all.insert(it.key());
    }
    QStringList paths = all.values();
    paths.sort();

    QList<Item> items;
    for (const QString &path : paths) {

        const QString l = local.value(path);
        const QString r = remote.value(path);
        const QString s = state.value(path);

        if (l.isEmpty() && r.isEmpty()) {
            items.append({path, Action::Forget});
        } else if (l == r) {

            if (s != r) {
                items.append({path, Action::Record});
            }
        } else if (r.isEmpty()) {

            if (s.isEmpty() || l != s) {
                items.append({path, Action::Upload});
            } else {
                items.append({path, Action::DeleteLocal});
            }
        } else if (l.isEmpty()) {

            if (s.isEmpty() || r != s) {
                items.append({path, Action::Download});
            } else {
                items.append({path, Action::DeleteRemote});
            }
        } else {

            if (s == l) {
                items.append({path, Action::Download});
            } else if (s == r) {
                items.append({path, Action::Upload});
            } else {
                items.append({path, Action::Conflict});
            }
        }
    }
    return items;
}

QString conflictName(const QString &path, int number)
{
    const int slash = path.lastIndexOf(QLatin1Char('/'));
    const QString dir = slash >= 0 ? path.left(slash + 1) : QString();
    const QString file = slash >= 0 ? path.mid(slash + 1) : path;
    const int dot = file.lastIndexOf(QLatin1Char('.'));

    const QString base = dot > 0 ? file.left(dot) : file;
    const QString ext = dot > 0 ? file.mid(dot) : QString();

    QString suffix = QStringLiteral(" (conflict from GitHub");
    if (number > 1) {
        suffix += QLatin1Char(' ') + QString::number(number);
    }
    suffix += QLatin1Char(')');
    return dir + base + suffix + ext;
}

namespace {

void scanDir(const QDir &root, const QString &relativeDir, ShaMap &result, QStringList *skipped)
{
    const QDir dir(relativeDir.isEmpty() ? root.path() : root.filePath(relativeDir));
    const QFileInfoList entries = dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
    for (const QFileInfo &info : entries) {
        const QString relative = relativeDir.isEmpty() ? info.fileName() : relativeDir + QLatin1Char('/') + info.fileName();
        if (info.isSymLink() || !isSyncablePath(relative)) {
            continue;
        }
        if (info.isDir()) {
            scanDir(root, relative, result, skipped);
            continue;
        }
        if (info.size() > kMaxFileSize) {
            if (skipped) {
                skipped->append(relative);
            }
            continue;
        }
        QFile file(info.absoluteFilePath());
        if (!file.open(QIODevice::ReadOnly)) {
            continue;
        }
        result.insert(relative, gitBlobSha(file.readAll()));
    }
}

}

ShaMap scanLocal(const QString &root, QStringList *skipped)
{
    ShaMap result;
    scanDir(QDir(root), QString(), result, skipped);
    return result;
}

}
