#include "tasks/TaskList.h"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringDecoder>
#include <QStringList>

namespace TaskList {

namespace {

constexpr int kMaxTaskLength = 200;

const QRegularExpression &leadingMarkers()
{
    static const QRegularExpression re(
        QStringLiteral(R"(^\s*(?:(?:#{1,6}|>|[-*+]|\d+[.)]|\[[ xX]\])(?:\s+|$))+)"));
    return re;
}

}

QString formatTask(const QString &selectedText, const QString &noteName)
{
    QStringList pieces;
    const QStringList lines = selectedText.split(QLatin1Char('\n'));
    for (QString line : lines) {
        line.remove(QLatin1Char('\r'));
        line.remove(leadingMarkers());
        line = line.simplified();
        if (!line.isEmpty()) {
            pieces << line;
        }
    }
    QString text = pieces.join(QLatin1Char(' '));
    if (text.isEmpty()) {
        return QString();
    }
    if (text.size() > kMaxTaskLength) {
        text = text.left(kMaxTaskLength).trimmed() + QStringLiteral("…");
    }

    QString task = QStringLiteral("- [ ] ") + text;
    if (!noteName.isEmpty()) {
        task += QStringLiteral(" ([[") + noteName + QStringLiteral("]])");
    }
    return task;
}

QString textToAppend(const QString &existing, const QString &taskLine)
{

    const QStringList lines = existing.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        QString trimmed = line;
        trimmed.remove(QLatin1Char('\r'));
        if (trimmed.trimmed() == taskLine) {
            return QString();
        }
    }

    QString suffix;
    if (existing.isEmpty()) {
        suffix = fileHeader();
    } else if (!existing.endsWith(QLatin1Char('\n'))) {
        suffix = QStringLiteral("\n");
    }
    suffix += taskLine + QLatin1Char('\n');
    return suffix;
}

int checkboxIndex(const QString &line)
{
    static const QRegularExpression re(QStringLiteral(R"(^\s*[-*+]\s+\[([ xX])\](?:\s|$))"));
    const QRegularExpressionMatch match = re.match(line);
    return match.hasMatch() ? match.capturedStart(1) : -1;
}

QChar toggledMark(QChar current)
{
    return current == QLatin1Char(' ') ? QLatin1Char('x') : QLatin1Char(' ');
}

Outcome addToFile(const QString &path, const QString &taskLine)
{
    Outcome outcome;

    QByteArray bytes;
    if (QFileInfo::exists(path)) {
        QFile in(path);
        if (!in.open(QIODevice::ReadOnly)) {
            outcome.error = in.errorString();
            return outcome;
        }
        bytes = in.readAll();
    }

    static const QByteArray bom("\xEF\xBB\xBF");
    const bool hasBom = bytes.startsWith(bom);
    if (hasBom) {
        bytes.remove(0, bom.size());
    }

    QStringDecoder decoder(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    QString text = decoder.decode(bytes);
    if (decoder.hasError()) {

        outcome.error = QStringLiteral("The tasks file is not valid UTF-8 text.");
        return outcome;
    }

    const bool crlf = text.contains(QStringLiteral("\r\n"));
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));

    const QString suffix = textToAppend(text, taskLine);
    if (suffix.isEmpty()) {
        outcome.status = Outcome::Status::Duplicate;
        return outcome;
    }

    text += suffix;
    if (crlf) {
        text.replace(QLatin1Char('\n'), QStringLiteral("\r\n"));
    }

    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly)) {
        outcome.error = out.errorString();
        return outcome;
    }
    QByteArray result = text.toUtf8();
    if (hasBom) {
        result.prepend(bom);
    }
    if (out.write(result) != result.size() || !out.commit()) {
        outcome.error = out.errorString();
        return outcome;
    }
    outcome.status = Outcome::Status::Added;
    return outcome;
}

bool ensureFile(const QString &path, QString *error)
{
    if (QFileInfo::exists(path)) {
        return true;
    }
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly)
        || out.write(fileHeader().toUtf8()) < 0 || !out.commit()) {
        if (error) {
            *error = out.errorString();
        }
        return false;
    }
    return true;
}

}
