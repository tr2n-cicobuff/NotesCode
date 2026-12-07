#pragma once

#include <QDateTime>
#include <QPlainTextEdit>
#include <QList>
#include <QPair>
#include <QTextDocument>
#include <QTextEdit>
#include <QString>
#include <optional>

#include "editor/Highlighter.h"

class QTimer;

class TextEditor : public QPlainTextEdit
{
    Q_OBJECT

public:

    enum class LoadResult {
        Ok,
        Binary,
        NotUtf8,
        TooLarge,
        ReadError
    };

    static constexpr qint64 maxFileSize = 10 * 1024 * 1024;

    explicit TextEditor(QWidget *parent = nullptr);

    LoadResult load(const QString &path);

    bool save();

    bool saveIfModified();

    enum class DiskState { Unchanged, Changed, Missing };
    DiskState diskState() const;

    LoadResult reloadFromDisk();

    bool saveCopy(const QString &path);

    void detach();

    QString filePath() const { return m_path; }
    void setFilePath(const QString &path) { m_path = path; }
    QString errorString() const { return m_error; }

    QString taskSourceText() const;

    bool toggleTaskOnCurrentLine();

    void appendAtEnd(const QString &text);

    void indentSelection(bool unindent);
    void toggleComment();

    void setSearch(const QString &text, QTextDocument::FindFlags flags);

    bool findNext(bool forward);

    bool findFromSelectionStart();

    bool replaceCurrent(const QString &with);

    int replaceAll(const QString &with);

    int matchCount() const { return m_matchCount; }
    bool matchCountCapped() const { return m_matchCapped; }
    static constexpr int kMaxHighlights = 5000;

signals:

    void searchChanged();
public:

    int lineNumberAreaWidth() const;
    void lineNumberAreaPaintEvent(QPaintEvent *event);

signals:

    void saveFailed(const QString &path, const QString &error);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void changeEvent(QEvent *event) override;

private slots:
    void updateLineNumberAreaWidth();
    void updateLineNumberArea(const QRect &rect, int dy);
    void highlightCurrentLine();
    void autosave();
    void refreshSearch();

private:

    QPair<int, int> selectedBlockRange() const;
    bool isDarkPalette() const;

    QByteArray encodedText() const;

    void updateDiskStamp();

    QString m_path;
    QString m_error;
    QDateTime m_diskTime;
    qint64 m_diskSize = -1;
    bool m_hasBom = false;
    bool m_crlf = false;
    bool m_loading = false;

    QWidget *m_lineNumberArea = nullptr;
    QTimer *m_saveTimer = nullptr;
    Highlighter *m_highlighter = nullptr;
    QString m_searchText;
    QTextDocument::FindFlags m_searchFlags;
    QList<QTextEdit::ExtraSelection> m_searchSelections;
    int m_matchCount = 0;
    bool m_matchCapped = false;
    std::optional<Highlighter::Language> m_language;
};
