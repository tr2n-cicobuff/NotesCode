#pragma once

#include <QByteArray>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

namespace SyncPlan {

using ShaMap = QMap<QString, QString>;

enum class Action {
    Download,
    Upload,
    DeleteLocal,
    DeleteRemote,
    Conflict,
    Record,
    Forget
};

struct Item {
    QString path;
    Action action;
};

constexpr qint64 kMaxFileSize = 5 * 1024 * 1024;

bool isSyncablePath(const QString &relativePath);

QString gitBlobSha(const QByteArray &content);

QList<Item> make(const ShaMap &local, const ShaMap &remote, const ShaMap &state);

QString conflictName(const QString &path, int number = 1);

ShaMap scanLocal(const QString &root, QStringList *skipped = nullptr);

}
