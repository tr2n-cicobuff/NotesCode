#pragma once

#include <QString>

namespace TaskList {

inline const QString fileName() { return QStringLiteral("tasks.md"); }

inline const QString fileHeader() { return QStringLiteral("# Tasks\n\n"); }

QString formatTask(const QString &selectedText, const QString &noteName);

QString textToAppend(const QString &existing, const QString &taskLine);

int checkboxIndex(const QString &line);

QChar toggledMark(QChar current);

struct Outcome {
    enum class Status { Added, Duplicate, Failed };
    Status status = Status::Failed;
    QString error;
};

Outcome addToFile(const QString &path, const QString &taskLine);

bool ensureFile(const QString &path, QString *error = nullptr);

}
