#include "Vault.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>

namespace {

const QString kTrashDir = QStringLiteral(".trash");

QString cleanAbsolute(const QString &path)
{
    return QDir::cleanPath(QFileInfo(path).absoluteFilePath());
}

QString uniquePath(const QString &dir, const QString &fileName)
{
    const QDir d(dir);
    if (!QFileInfo::exists(d.filePath(fileName))) {
        return d.filePath(fileName);
    }

    const QFileInfo info(fileName);
    const QString base = info.completeBaseName();
    const QString suffix = info.suffix();

    for (int n = 2;; ++n) {
        const QString candidate = suffix.isEmpty()
                                      ? QStringLiteral("%1 (%2)").arg(base).arg(n)
                                      : QStringLiteral("%1 (%2).%3").arg(base).arg(n).arg(suffix);
        if (!QFileInfo::exists(d.filePath(candidate))) {
            return d.filePath(candidate);
        }
    }
}

QString importName(const QString &original)
{
    if (Vault::isValidName(original)) {
        return original;
    }
    QString name = original;
    for (QChar &ch : name) {
        if (QStringLiteral("\\/:*?\"<>|").contains(ch) || ch.unicode() < 32) {
            ch = QLatin1Char('_');
        }
    }
    while (name.endsWith(QLatin1Char('.')) || name.endsWith(QLatin1Char(' '))) {
        name.chop(1);
    }
    if (name.isEmpty() || !Vault::isValidName(name)) {
        name.prepend(QLatin1Char('_'));
    }
    return Vault::isValidName(name) ? name : QStringLiteral("imported");
}

bool copyDirectory(const QString &from, const QString &to)
{
    if (!QDir().mkpath(to)) {
        return false;
    }
    const QDir src(from);
    const QFileInfoList entries =
        src.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    for (const QFileInfo &entry : entries) {
        if (entry.isSymLink()) {
            continue;
        }
        const QString target = QDir(to).filePath(importName(entry.fileName()));
        if (entry.isDir()) {
            if (!copyDirectory(entry.absoluteFilePath(), target)) {
                return false;
            }
        } else if (!QFile::copy(entry.absoluteFilePath(), target)) {
            return false;
        }
    }
    return true;
}

}

Vault::Vault(QObject *parent)
    : QObject(parent)
{
}

Qt::CaseSensitivity Vault::pathCase()
{
#ifdef Q_OS_WIN
    return Qt::CaseInsensitive;
#else
    return Qt::CaseSensitive;
#endif
}

void Vault::setRoot(const QString &path)
{
    const QString cleaned = path.isEmpty() ? QString() : cleanAbsolute(path);
    if (cleaned == m_root) {
        return;
    }
    m_root = cleaned;
    emit rootChanged(m_root);
}

void Vault::removeEmptyParents(const QString &filePath, const QString &root)
{
    const QString rootPath = QDir::cleanPath(QDir(root).absolutePath());
    QDir dir = QFileInfo(filePath).absoluteDir();

    while (QDir::cleanPath(dir.absolutePath()) != rootPath
           && QDir::cleanPath(dir.absolutePath()).startsWith(rootPath + QLatin1Char('/'))
           && dir.isEmpty(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System)) {
        const QString name = dir.dirName();
        if (!dir.cdUp() || !dir.rmdir(name)) {
            break;
        }
    }
}

bool Vault::isValid() const
{
    return !m_root.isEmpty() && QDir(m_root).exists();
}

bool Vault::isInside(const QString &path, bool allowRoot) const
{
    if (m_root.isEmpty()) {
        return false;
    }

    const QString p = cleanAbsolute(path);
    if (p.compare(m_root, pathCase()) == 0) {
        return allowRoot;
    }

    return p.startsWith(m_root + QLatin1Char('/'), pathCase());
}

bool Vault::isValidName(const QString &name, QString *reason)
{

    auto fail = [reason](const QString &why) {
        if (reason) {
            *reason = why;
        }
        return false;
    };

    if (name.trimmed().isEmpty()) {
        return fail(tr("The name is empty."));
    }
    if (name.size() > 255) {
        return fail(tr("The name is too long."));
    }
    if (name == QLatin1String(".") || name == QLatin1String("..")) {
        return fail(tr("This name is not allowed."));
    }
    if (name.compare(kTrashDir, Qt::CaseInsensitive) == 0) {
        return fail(tr("This name is reserved for the trash folder."));
    }

    static const QString forbidden = QStringLiteral("\\/:*?\"<>|");
    for (const QChar ch : name) {
        if (forbidden.contains(ch) || ch.unicode() < 32) {
            return fail(tr("The name cannot contain any of these characters:  \\  /  :  *  ?  \"  <  >  |"));
        }
    }

    if (name.endsWith(QLatin1Char('.')) || name.endsWith(QLatin1Char(' '))) {
        return fail(tr("The name cannot end with a dot or a space."));
    }

    static const QStringList reserved = {
        "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5",
        "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4",
        "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"};
    const QString stem = name.section(QLatin1Char('.'), 0, 0).toUpper();
    if (reserved.contains(stem)) {
        return fail(tr("This name is reserved by Windows."));
    }

    return true;
}

Vault::Result Vault::prepareNewPath(const QString &parentDir, const QString &name) const
{
    if (!isValid()) {
        return Result::failure(tr("No vault is open."));
    }
    if (!isInside(parentDir, true) || !QFileInfo(parentDir).isDir()) {
        return Result::failure(tr("The target folder is not inside the vault."));
    }

    QString reason;
    if (!isValidName(name, &reason)) {
        return Result::failure(reason);
    }

    const QString path = QDir(parentDir).filePath(name);
    if (QFileInfo::exists(path)) {
        return Result::failure(tr("\"%1\" already exists.").arg(name));
    }
    return Result::success(path);
}

Vault::Result Vault::createNote(const QString &parentDir, const QString &name)
{

    QString finalName = name.trimmed();
    QString reason;
    if (!isValidName(finalName, &reason)) {
        return Result::failure(reason);
    }

    if (QFileInfo(finalName).suffix().isEmpty()) {
        finalName += QStringLiteral(".md");
    }

    const Result check = prepareNewPath(parentDir, finalName);
    if (!check.ok) {
        return check;
    }

    QFile file(check.path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        return Result::failure(tr("Could not create the file: %1").arg(file.errorString()));
    }
    file.close();
    return Result::success(check.path);
}

Vault::Result Vault::createFolder(const QString &parentDir, const QString &name)
{
    const Result check = prepareNewPath(parentDir, name.trimmed());
    if (!check.ok) {
        return check;
    }

    if (!QDir().mkdir(check.path)) {
        return Result::failure(tr("Could not create the folder."));
    }
    return Result::success(check.path);
}

Vault::Result Vault::rename(const QString &path, const QString &newName)
{
    if (!isInside(path, false)) {
        return Result::failure(tr("This item cannot be renamed."));
    }

    const QFileInfo info(path);
    if (!info.exists()) {
        return Result::failure(tr("The item no longer exists."));
    }

    const QString name = newName.trimmed();
    QString reason;
    if (!isValidName(name, &reason)) {
        return Result::failure(reason);
    }
    if (name == info.fileName()) {
        return Result::success(path);
    }

    const QString newPath = info.dir().filePath(name);

    const bool onlyCaseChange = newPath.compare(info.absoluteFilePath(), Qt::CaseInsensitive) == 0;
    if (QFileInfo::exists(newPath) && !onlyCaseChange) {
        return Result::failure(tr("\"%1\" already exists.").arg(name));
    }

    if (!QDir().rename(info.absoluteFilePath(), newPath)) {
        return Result::failure(tr("Could not rename the item."));
    }
    return Result::success(newPath);
}

Vault::Result Vault::moveToTrash(const QString &path)
{
    if (!isInside(path, false)) {
        return Result::failure(tr("This item cannot be deleted."));
    }

    const QFileInfo info(path);
    if (!info.exists()) {
        return Result::failure(tr("The item no longer exists."));
    }

    const QString trashPath = QDir(m_root).filePath(kTrashDir);
    if (cleanAbsolute(path).startsWith(trashPath + QLatin1Char('/'), pathCase())) {
        return Result::failure(tr("The item is already in the trash."));
    }

    if (!QDir().mkpath(trashPath)) {
        return Result::failure(tr("Could not create the trash folder."));
    }

    const QString target = uniquePath(trashPath, info.fileName());
    if (!QDir().rename(info.absoluteFilePath(), target)) {
        return Result::failure(tr("Could not move the item to the trash."));
    }
    return Result::success(target);
}

Vault::Result Vault::importPath(const QString &sourcePath, const QString &destDir)
{
    if (!isInside(destDir, true) || !QFileInfo(destDir).isDir()) {
        return Result::failure(tr("The destination folder is not inside the vault."));
    }

    const QFileInfo info(sourcePath);
    if (!info.exists() || info.isSymLink()) {
        return Result::failure(tr("\"%1\" does not exist or is a link.").arg(info.fileName()));
    }

    const QString source = cleanAbsolute(sourcePath);
    const QString dest = cleanAbsolute(destDir);

    if (info.isDir() && (dest == source || dest.startsWith(source + QLatin1Char('/'), pathCase()))) {
        return Result::failure(tr("A folder cannot be imported into itself."));
    }

    if (source.startsWith(QDir(m_root).filePath(kTrashDir) + QLatin1Char('/'), pathCase())) {
        return Result::failure(tr("Items in the trash cannot be imported."));
    }

    const QString target = uniquePath(dest, importName(info.fileName()));

    if (info.isDir()) {
        if (!copyDirectory(source, target)) {

            QDir(target).removeRecursively();
            return Result::failure(tr("Could not copy the folder \"%1\".").arg(info.fileName()));
        }
    } else if (!QFile::copy(source, target)) {
        QFile::remove(target);
        return Result::failure(tr("Could not copy the file \"%1\".").arg(info.fileName()));
    }
    return Result::success(target);
}
