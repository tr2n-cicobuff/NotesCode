#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

namespace RunPlan {

struct Step {
    QString program;
    QStringList args;

    QString pathPrefix;
    bool isBuild = false;
};

struct Plan {
    QList<Step> steps;
    QString error;

    QString missingTool;

    bool ok() const { return error.isEmpty(); }
};

using ToolFinder = std::function<QString(const QString &tool)>;

bool isRunnable(const QString &filePath);

Plan make(const QString &filePath, const QString &buildDir, const ToolFinder &find);

QString javaMainClass(const QString &fileBaseName, const QString &sourceText);

}
