#include "Tools.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QStringList>
#include <QtGlobal>

namespace Tools {

namespace {

QStringList namesFor(const QString &tool)
{
    if (tool == QLatin1String("python")) {
#ifdef Q_OS_WIN
        return {QStringLiteral("python"), QStringLiteral("py")};
#else
        return {QStringLiteral("python3"), QStringLiteral("python")};
#endif
    }
    return {tool};
}

QStringList extraDirs(const QString &tool)
{
    QStringList dirs;
#ifdef Q_OS_WIN
    if (tool == QLatin1String("g++") || tool == QLatin1String("gcc")) {

        for (const QString &drive : {QStringLiteral("C:/Qt/Tools"), QStringLiteral("D:/Qt/Tools")}) {
            QDir toolsDir(drive);
            const QStringList kits = toolsDir.entryList({QStringLiteral("mingw*")}, QDir::Dirs, QDir::Name | QDir::Reversed);
            for (const QString &kit : kits) {
                dirs << toolsDir.filePath(kit + QStringLiteral("/bin"));
            }
        }
    }
#endif
    if (tool == QLatin1String("javac") || tool == QLatin1String("java")) {
        const QString javaHome = qEnvironmentVariable("JAVA_HOME");
        if (!javaHome.isEmpty()) {
            dirs << QDir(javaHome).filePath(QStringLiteral("bin"));
        }
    }
    return dirs;
}

}

QString find(const QString &tool, const QString &savedPath)
{

    if (!savedPath.isEmpty() && QFileInfo(savedPath).isExecutable()) {
        return savedPath;
    }
    for (const QString &name : namesFor(tool)) {

        QString found = QStandardPaths::findExecutable(name);
#ifdef Q_OS_WIN

        if (found.contains(QStringLiteral("WindowsApps"), Qt::CaseInsensitive)) {
            found.clear();
        }
#endif
        if (!found.isEmpty()) {
            return found;
        }

        for (const QString &dir : extraDirs(tool)) {
            found = QStandardPaths::findExecutable(name, {dir});
            if (!found.isEmpty()) {
                return found;
            }
        }
    }
    return QString();
}

}
