#include "TextEditor.h"

#include <climits>
#include <QPair>
#include <QScrollBar>

#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QSaveFile>
#include <QStringConverter>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTimer>

#include "editor/Highlighter.h"
#include "tasks/TaskList.h"

namespace {

class LineNumberArea : public QWidget
{
public:
    explicit LineNumberArea(TextEditor *editor)
        : QWidget(editor)
        , m_editor(editor)
    {
    }

    QSize sizeHint() const override { return QSize(m_editor->lineNumberAreaWidth(), 0); }

protected:
    void paintEvent(QPaintEvent *event) override { m_editor->lineNumberAreaPaintEvent(event); }

private:
    TextEditor *m_editor;
};

const int kAutosaveDelayMs = 1000;
const int kTabSize = 4;

}

TextEditor::TextEditor(QWidget *parent)
    : QPlainTextEdit(parent)
{

    m_lineNumberArea = new LineNumberArea(this);

    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(kAutosaveDelayMs);

    setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    setFrameShape(QFrame::NoFrame);
    document()->setDocumentMargin(10);

    connect(this, &QPlainTextEdit::blockCountChanged, this, &TextEditor::updateLineNumberAreaWidth);
    connect(this, &QPlainTextEdit::updateRequest, this, &TextEditor::updateLineNumberArea);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, &TextEditor::highlightCurrentLine);

    connect(document(), &QTextDocument::contentsChanged, this, [this] {
        if (!m_loading) {
            m_saveTimer->start();
        }
    });
    connect(m_saveTimer, &QTimer::timeout, this, &TextEditor::autosave);

    connect(document(), &QTextDocument::contentsChanged, this, &TextEditor::refreshSearch);

    updateLineNumberAreaWidth();
    highlightCurrentLine();
}

TextEditor::LoadResult TextEditor::load(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        m_error = file.errorString();
        return LoadResult::ReadError;
    }
    if (file.size() > maxFileSize) {
        return LoadResult::TooLarge;
    }

    QByteArray data = file.readAll();
    if (file.error() != QFile::NoError) {
        m_error = file.errorString();
        return LoadResult::ReadError;
    }

    if (data.left(8000).contains('\0')) {
        return LoadResult::Binary;
    }

    static const QByteArray bom("\xEF\xBB\xBF");
    const bool hasBom = data.startsWith(bom);
    if (hasBom) {
        data.remove(0, bom.size());
    }

    QStringDecoder decoder(QStringConverter::Utf8);
    QString text = decoder(data);
    if (decoder.hasError()) {
        return LoadResult::NotUtf8;
    }

    const bool crlf = text.contains(QLatin1String("\r\n"));
    if (crlf) {
        text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    }

    m_loading = true;
    setPlainText(text);
    document()->setModified(false);
    m_loading = false;

    m_path = path;
    m_hasBom = hasBom;
    m_crlf = crlf;
    m_error.clear();

    const QString suffix = QFileInfo(path).suffix().toLower();
    const bool isProse = suffix.isEmpty() || suffix == QLatin1String("md")
                         || suffix == QLatin1String("markdown") || suffix == QLatin1String("txt");

    setLineWrapMode(isProse ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);

    delete m_highlighter;
    m_highlighter = nullptr;
    m_language = Highlighter::languageForSuffix(suffix);
    if (m_language) {
        m_highlighter = new Highlighter(document(), *m_language, isDarkPalette());
    }

    updateDiskStamp();
    return LoadResult::Ok;
}

QByteArray TextEditor::encodedText() const
{
    QString text = toPlainText();
    if (m_crlf) {
        text.replace(QLatin1Char('\n'), QLatin1String("\r\n"));
    }
    QByteArray data = text.toUtf8();
    if (m_hasBom) {
        data.prepend("\xEF\xBB\xBF");
    }
    return data;
}

void TextEditor::updateDiskStamp()
{
    const QFileInfo info(m_path);
    m_diskTime = info.lastModified();
    m_diskSize = info.size();
}

TextEditor::DiskState TextEditor::diskState() const
{
    if (m_path.isEmpty()) {
        return DiskState::Unchanged;
    }
    const QFileInfo info(m_path);
    if (!info.exists()) {
        return DiskState::Missing;
    }
    if (info.lastModified() != m_diskTime || info.size() != m_diskSize) {
        return DiskState::Changed;
    }
    return DiskState::Unchanged;
}

TextEditor::LoadResult TextEditor::reloadFromDisk()
{
    const int position = textCursor().position();
    const int scroll = verticalScrollBar()->value();
    const LoadResult result = load(m_path);
    if (result == LoadResult::Ok) {
        QTextCursor cursor(document());
        cursor.setPosition(qMin(position, qMax(0, document()->characterCount() - 1)));
        setTextCursor(cursor);
        verticalScrollBar()->setValue(scroll);
    }
    return result;
}

bool TextEditor::saveCopy(const QString &path)
{
    const QByteArray data = encodedText();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        m_error = file.errorString();
        return false;
    }
    return true;
}

bool TextEditor::save()
{
    if (m_path.isEmpty()) {
        return true;
    }

    const QByteArray data = encodedText();

    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly)) {
        m_error = file.errorString();
        emit saveFailed(m_path, m_error);
        return false;
    }
    if (file.write(data) != data.size() || !file.commit()) {
        m_error = file.errorString();
        emit saveFailed(m_path, m_error);
        return false;
    }

    document()->setModified(false);
    m_error.clear();
    updateDiskStamp();
    return true;
}

bool TextEditor::saveIfModified()
{
    if (!document()->isModified() || m_path.isEmpty()) {
        return true;
    }
    return save();
}

void TextEditor::detach()
{
    m_saveTimer->stop();
    m_path.clear();
}

void TextEditor::autosave()
{

    if (diskState() == DiskState::Changed) {
        return;
    }
    saveIfModified();
}

void TextEditor::keyPressEvent(QKeyEvent *event)
{
    const bool plainKey = !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));

    if (plainKey && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)) {
        QTextCursor cursor = textCursor();
        const QString line = cursor.block().text();

        int indentLength = 0;
        while (indentLength < line.size() && indentLength < cursor.positionInBlock()
               && (line[indentLength] == QLatin1Char(' ') || line[indentLength] == QLatin1Char('\t'))) {
            ++indentLength;
        }
        QString indent = line.left(indentLength);

        if (m_language && *m_language != Highlighter::Language::Markdown) {
            QString before = line.left(cursor.positionInBlock());
            while (before.endsWith(QLatin1Char(' ')) || before.endsWith(QLatin1Char('\t'))) {
                before.chop(1);
            }
            const bool opensBlock = before.endsWith(QLatin1Char('{'))
                || (*m_language == Highlighter::Language::Python && before.endsWith(QLatin1Char(':')));
            if (opensBlock && !cursor.hasSelection()) {
                indent += QString(kTabSize, QLatin1Char(' '));
            }
        }

        QPlainTextEdit::keyPressEvent(event);
        textCursor().insertText(indent);
        return;
    }

    if (event->key() == Qt::Key_Tab && event->modifiers() == Qt::NoModifier) {
        const QTextCursor cursor = textCursor();

        if (cursor.hasSelection()) {
            indentSelection(false);
        } else {
            const int column = cursor.positionInBlock();
            textCursor().insertText(QString(kTabSize - column % kTabSize, QLatin1Char(' ')));
        }
        return;
    }

    if (event->key() == Qt::Key_Backtab) {
        indentSelection(true);
        return;
    }

    QPlainTextEdit::keyPressEvent(event);
}

QPair<int, int> TextEditor::selectedBlockRange() const
{
    const QTextCursor cursor = textCursor();
    const int first = document()->findBlock(cursor.selectionStart()).blockNumber();
    int last = document()->findBlock(cursor.selectionEnd()).blockNumber();

    if (cursor.hasSelection() && last > first
        && cursor.selectionEnd() == document()->findBlockByNumber(last).position()) {
        --last;
    }
    return {first, last};
}

void TextEditor::indentSelection(bool unindent)
{
    const QPair<int, int> range = selectedBlockRange();

    QTextCursor edit = textCursor();
    edit.beginEditBlock();
    for (int number = range.first; number <= range.second; ++number) {
        QTextCursor lineCursor(document()->findBlockByNumber(number));
        if (unindent) {
            const QString text = lineCursor.block().text();
            int remove = 0;
            if (text.startsWith(QLatin1Char('\t'))) {
                remove = 1;
            } else {
                while (remove < kTabSize && remove < text.size() && text[remove] == QLatin1Char(' ')) {
                    ++remove;
                }
            }
            lineCursor.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, remove);
            lineCursor.removeSelectedText();
        } else if (!lineCursor.block().text().isEmpty()) {
            lineCursor.insertText(QString(kTabSize, QLatin1Char(' ')));
        }
    }
    edit.endEditBlock();
}

void TextEditor::toggleComment()
{
    if (!m_language) {
        return;
    }
    const QString marker = Highlighter::lineCommentPrefix(*m_language);
    if (marker.isEmpty()) {
        return;
    }
    const QPair<int, int> range = selectedBlockRange();

    bool allCommented = true;
    bool anyText = false;
    for (int number = range.first; number <= range.second; ++number) {
        const QString trimmed = document()->findBlockByNumber(number).text().trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }
        anyText = true;
        if (!trimmed.startsWith(marker)) {
            allCommented = false;
            break;
        }
    }
    if (!anyText) {
        return;
    }

    int minIndent = INT_MAX;
    for (int number = range.first; number <= range.second; ++number) {
        const QString text = document()->findBlockByNumber(number).text();
        if (text.trimmed().isEmpty()) {
            continue;
        }
        int indent = 0;
        while (indent < text.size() && text[indent].isSpace()) {
            ++indent;
        }
        minIndent = qMin(minIndent, indent);
    }

    QTextCursor edit = textCursor();
    edit.beginEditBlock();
    for (int number = range.first; number <= range.second; ++number) {
        QTextBlock block = document()->findBlockByNumber(number);
        const QString text = block.text();
        if (text.trimmed().isEmpty()) {
            continue;
        }
        QTextCursor lineCursor(block);
        if (allCommented) {
            int pos = 0;
            while (pos < text.size() && text[pos].isSpace()) {
                ++pos;
            }
            int length = marker.size();
            if (pos + length < text.size() && text[pos + length] == QLatin1Char(' ')) {
                ++length;
            }
            lineCursor.setPosition(block.position() + pos);
            lineCursor.setPosition(block.position() + pos + length, QTextCursor::KeepAnchor);
            lineCursor.removeSelectedText();
        } else {
            lineCursor.setPosition(block.position() + minIndent);
            lineCursor.insertText(marker + QLatin1Char(' '));
        }
    }
    edit.endEditBlock();
}

int TextEditor::lineNumberAreaWidth() const
{
    int digits = 3;
    int maxLine = qMax(1, blockCount());
    while (maxLine >= 1000) {
        maxLine /= 10;
        ++digits;
    }
    return 16 + fontMetrics().horizontalAdvance(QLatin1Char('9')) * digits;
}

void TextEditor::updateLineNumberAreaWidth()
{

    setViewportMargins(lineNumberAreaWidth(), 0, 0, 0);
}

void TextEditor::updateLineNumberArea(const QRect &rect, int dy)
{
    if (dy != 0) {
        m_lineNumberArea->scroll(0, dy);
    } else {
        m_lineNumberArea->update(0, rect.y(), m_lineNumberArea->width(), rect.height());
    }
    if (rect.contains(viewport()->rect())) {
        updateLineNumberAreaWidth();
    }
}

void TextEditor::resizeEvent(QResizeEvent *event)
{
    QPlainTextEdit::resizeEvent(event);
    const QRect area = contentsRect();
    m_lineNumberArea->setGeometry(QRect(area.left(), area.top(), lineNumberAreaWidth(), area.height()));
}

void TextEditor::lineNumberAreaPaintEvent(QPaintEvent *event)
{
    QPainter painter(m_lineNumberArea);
    painter.fillRect(event->rect(), palette().color(QPalette::Window));

    QTextBlock block = firstVisibleBlock();
    int blockNumber = block.blockNumber();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + qRound(blockBoundingRect(block).height());
    const int currentLine = textCursor().blockNumber();

    while (block.isValid() && top <= event->rect().bottom()) {
        if (block.isVisible() && bottom >= event->rect().top()) {
            painter.setPen(blockNumber == currentLine ? palette().color(QPalette::Text)
                                                      : palette().color(QPalette::PlaceholderText));
            painter.drawText(0, top, m_lineNumberArea->width() - 8, fontMetrics().height(),
                             Qt::AlignRight, QString::number(blockNumber + 1));
        }
        block = block.next();
        top = bottom;
        bottom = top + qRound(blockBoundingRect(block).height());
        ++blockNumber;
    }
}

void TextEditor::highlightCurrentLine()
{

    QList<QTextEdit::ExtraSelection> selections;

    selections = m_searchSelections;
    if (!isReadOnly()) {
        QTextEdit::ExtraSelection selection;
        selection.format.setBackground(palette().color(QPalette::AlternateBase));
        selection.format.setProperty(QTextFormat::FullWidthSelection, true);
        selection.cursor = textCursor();
        selection.cursor.clearSelection();
        selections.prepend(selection);
    }
    setExtraSelections(selections);
    m_lineNumberArea->update();
}

void TextEditor::setSearch(const QString &text, QTextDocument::FindFlags flags)
{
    m_searchText = text;
    m_searchFlags = flags;
    refreshSearch();
}

void TextEditor::refreshSearch()
{
    m_searchSelections.clear();
    m_matchCount = 0;
    m_matchCapped = false;

    if (!m_searchText.isEmpty()) {
        QTextEdit::ExtraSelection selection;
        selection.format.setBackground(isDarkPalette() ? QColor("#5E5320") : QColor("#F6E7A6"));

        QTextCursor cursor(document());
        while (true) {

            cursor = document()->find(m_searchText, cursor, m_searchFlags);
            if (cursor.isNull()) {
                break;
            }
            if (m_matchCount == kMaxHighlights) {
                m_matchCapped = true;
                break;
            }
            ++m_matchCount;
            selection.cursor = cursor;
            m_searchSelections.append(selection);
        }
    }
    highlightCurrentLine();
    emit searchChanged();
}

bool TextEditor::findNext(bool forward)
{
    if (m_searchText.isEmpty()) {
        return false;
    }
    QTextDocument::FindFlags flags = m_searchFlags;
    if (!forward) {
        flags |= QTextDocument::FindBackward;
    }

    QTextCursor found = document()->find(m_searchText, textCursor(), flags);
    if (found.isNull()) {

        QTextCursor edge(document());
        if (!forward) {
            edge.movePosition(QTextCursor::End);
        }
        found = document()->find(m_searchText, edge, flags);
    }
    if (found.isNull()) {
        return false;
    }
    setTextCursor(found);
    return true;
}

bool TextEditor::findFromSelectionStart()
{
    QTextCursor cursor = textCursor();
    cursor.setPosition(cursor.selectionStart());
    setTextCursor(cursor);
    return findNext(true);
}

bool TextEditor::replaceCurrent(const QString &with)
{
    if (m_searchText.isEmpty()) {
        return false;
    }

    const Qt::CaseSensitivity cs = (m_searchFlags & QTextDocument::FindCaseSensitively)
                                       ? Qt::CaseSensitive
                                       : Qt::CaseInsensitive;
    QTextCursor cursor = textCursor();
    const bool selectionIsMatch = cursor.hasSelection()
        && QString::compare(cursor.selectedText(), m_searchText, cs) == 0;
    if (selectionIsMatch) {
        cursor.insertText(with);
        setTextCursor(cursor);
    }
    findNext(true);
    return selectionIsMatch;
}

int TextEditor::replaceAll(const QString &with)
{
    if (m_searchText.isEmpty()) {
        return 0;
    }
    int count = 0;
    QTextCursor cursor(document());
    cursor.beginEditBlock();
    QTextCursor position(document());
    while (true) {
        position = document()->find(m_searchText, position, m_searchFlags);
        if (position.isNull()) {
            break;
        }
        position.insertText(with);
        ++count;
    }
    cursor.endEditBlock();
    return count;
}

bool TextEditor::isDarkPalette() const
{

    return palette().color(QPalette::Base).lightness() < 128;
}

void TextEditor::changeEvent(QEvent *event)
{
    QPlainTextEdit::changeEvent(event);

    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange) {
        if (m_highlighter) {
            m_highlighter->setDarkMode(isDarkPalette());
        }
        refreshSearch();
    }
}

QString TextEditor::taskSourceText() const
{
    const QTextCursor cursor = textCursor();
    if (cursor.hasSelection()) {

        return cursor.selection().toPlainText().replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
    }
    return cursor.block().text();
}

bool TextEditor::toggleTaskOnCurrentLine()
{
    const QTextBlock block = textCursor().block();
    const int index = TaskList::checkboxIndex(block.text());
    if (index < 0) {
        return false;
    }

    QTextCursor edit(document());
    edit.setPosition(block.position() + index);
    edit.setPosition(block.position() + index + 1, QTextCursor::KeepAnchor);
    edit.insertText(QString(TaskList::toggledMark(block.text().at(index))));
    return true;
}

void TextEditor::appendAtEnd(const QString &text)
{
    QTextCursor edit(document());
    edit.movePosition(QTextCursor::End);
    edit.insertText(text);
}
