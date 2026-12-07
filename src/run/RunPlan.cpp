#include "RunPlan.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QRegularExpression>

namespace RunPlan {

namespace {

enum class Kind {
    None,
    C,
    Cpp,
    Python,
    Java
};

Kind kindForSuffix(const QString &suffix)
{
    if (suffix == QLatin1String("cpp") || suffix == QLatin1String("cc") || suffix == QLatin1String("cxx")) {
        return Kind::Cpp;
    }
    if (suffix == QLatin1String("c")) {
        return Kind::C;
    }
    if (suffix == QLatin1String("py") || suffix == QLatin1String("pyw")) {
        return Kind::Python;
    }
    if (suffix == QLatin1String("java")) {
        return Kind::Java;
    }
    return Kind::None;
}

Step makeStep(const QString &program, const QStringList &args, bool isBuild)
{
    Step step;
    step.program = program;
    step.args = args;
    step.pathPrefix = QFileInfo(program).absolutePath();
    step.isBuild = isBuild;
    return step;
}

Plan missing(const QString &tool, const QString &hint)
{
    Plan plan;
    plan.missingTool = tool;
    plan.error = QObject::tr("\"%1\" was not found. %2").arg(tool, hint);
    return plan;
}

}

bool isRunnable(const QString &filePath)
{
    return kindForSuffix(QFileInfo(filePath).suffix().toLower()) != Kind::None;
}

QString javaMainClass(const QString &fileBaseName, const QString &sourceText)
{

    static const QRegularExpression packageLine(QStringLiteral("^\\s*package\\s+([A-Za-z_][\\w.]*)\\s*;"),
                                                QRegularExpression::MultilineOption);
    const QRegularExpressionMatch match = packageLine.match(sourceText);
    if (match.hasMatch()) {
        return match.captured(1) + QLatin1Char('.') + fileBaseName;
    }
    return fileBaseName;
}

Plan make(const QString &filePath, const QString &buildDir, const ToolFinder &find)
{
    const QFileInfo info(filePath);
    const Kind kind = kindForSuffix(info.suffix().toLower());
    const QString file = QDir::toNativeSeparators(info.absoluteFilePath());
    const QString exeName = info.completeBaseName();
    Plan plan;

    switch (kind) {
    case Kind::None:
        plan.error = QObject::tr("Don't know how to run \".%1\" files. Supported: C, C++, Python, Java.")
                         .arg(info.suffix());
        return plan;

    case Kind::Python: {
        const QString python = find(QStringLiteral("python"));
        if (python.isEmpty()) {
            return missing(QStringLiteral("python"),
                           QObject::tr("Install Python and add it to PATH, or point to python.exe."));
        }

        plan.steps.append(makeStep(python, {QStringLiteral("-u"), file}, false));
        return plan;
    }

    case Kind::C:
    case Kind::Cpp: {
        const bool cpp = kind == Kind::Cpp;
        const QString tool = cpp ? QStringLiteral("g++") : QStringLiteral("gcc");
        const QString compiler = find(tool);
        if (compiler.isEmpty()) {
            return missing(tool, QObject::tr("Install MinGW (it comes with Qt) or add the compiler to PATH."));
        }
        const QString exePath = QDir(buildDir).filePath(
#ifdef Q_OS_WIN
            exeName + QStringLiteral(".exe"));
#else
            exeName);
#endif
        QStringList args = {cpp ? QStringLiteral("-std=c++17") : QStringLiteral("-std=c11"),
                            QStringLiteral("-Wall"), QStringLiteral("-Wextra"),
                            file, QStringLiteral("-o"), QDir::toNativeSeparators(exePath)};
        if (!cpp) {
            args << QStringLiteral("-lm");
        }
        plan.steps.append(makeStep(compiler, args, true));

        Step run = makeStep(QDir::toNativeSeparators(exePath), {}, false);
        run.pathPrefix = QFileInfo(compiler).absolutePath();
        plan.steps.append(run);
        return plan;
    }

    case Kind::Java: {
        const QString javac = find(QStringLiteral("javac"));
        if (javac.isEmpty()) {
            return missing(QStringLiteral("javac"),
                           QObject::tr("Install a JDK (not just a JRE) and add it to PATH."));
        }
        const QString java = find(QStringLiteral("java"));
        if (java.isEmpty()) {
            return missing(QStringLiteral("java"), QObject::tr("Install a JDK and add it to PATH."));
        }
        QFile source(info.absoluteFilePath());
        QString text;
        if (source.open(QIODevice::ReadOnly)) {
            text = QString::fromUtf8(source.read(64 * 1024));
        }
        const QString mainClass = javaMainClass(info.completeBaseName(), text);
        const QString classes = QDir::toNativeSeparators(buildDir);
        plan.steps.append(makeStep(javac,
                                   {QStringLiteral("-encoding"), QStringLiteral("UTF-8"),
                                    QStringLiteral("-d"), classes, file},
                                   true));
        plan.steps.append(makeStep(java,
                                   {QStringLiteral("-Dfile.encoding=UTF-8"),

                                    QStringLiteral("-Dstdout.encoding=UTF-8"), QStringLiteral("-Dstderr.encoding=UTF-8"),
                                    QStringLiteral("-Dsun.stdout.encoding=UTF-8"), QStringLiteral("-Dsun.stderr.encoding=UTF-8"),
                                    QStringLiteral("-cp"), classes, mainClass},
                                   false));
        return plan;
    }
    }
    return plan;
}

}
