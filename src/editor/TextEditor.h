#pragma once

#include <QPlainTextEdit>
#include <QString>

class Highlighter;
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

    void detach();

    QString filePath() const { return m_path; }
    void setFilePath(const QString &path) { m_path = path; }
    QString errorString() const { return m_error; }

    QString taskSourceText() const;

    bool toggleTaskOnCurrentLine();

    void appendAtEnd(const QString &text);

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

private:
    bool isDarkPalette() const;

    QString m_path;
    QString m_error;
    bool m_hasBom = false;
    bool m_crlf = false;
    bool m_loading = false;

    QWidget *m_lineNumberArea = nullptr;
    QTimer *m_saveTimer = nullptr;
    Highlighter *m_highlighter = nullptr;
};
