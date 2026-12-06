#include "TextEditor.h"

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
    if (suffix == QLatin1String("md") || suffix == QLatin1String("markdown")) {
        m_highlighter = new Highlighter(document(), Highlighter::Language::Markdown, isDarkPalette());
    }

    return LoadResult::Ok;
}

bool TextEditor::save()
{
    if (m_path.isEmpty()) {
        return true;
    }

    QString text = toPlainText();
    if (m_crlf) {
        text.replace(QLatin1Char('\n'), QLatin1String("\r\n"));
    }
    QByteArray data = text.toUtf8();
    if (m_hasBom) {
        data.prepend("\xEF\xBB\xBF");
    }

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
        const QString indent = line.left(indentLength);

        QPlainTextEdit::keyPressEvent(event);
        textCursor().insertText(indent);
        return;
    }

    if (event->key() == Qt::Key_Tab && event->modifiers() == Qt::NoModifier) {

        if (!textCursor().hasSelection()) {
            const int column = textCursor().positionInBlock();
            textCursor().insertText(QString(kTabSize - column % kTabSize, QLatin1Char(' ')));
        }
        return;
    }

    QPlainTextEdit::keyPressEvent(event);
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
    if (!isReadOnly()) {
        QTextEdit::ExtraSelection selection;
        selection.format.setBackground(palette().color(QPalette::AlternateBase));
        selection.format.setProperty(QTextFormat::FullWidthSelection, true);
        selection.cursor = textCursor();
        selection.cursor.clearSelection();
        selections.append(selection);
    }
    setExtraSelections(selections);
    m_lineNumberArea->update();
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
        highlightCurrentLine();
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
