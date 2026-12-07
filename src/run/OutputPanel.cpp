#include "OutputPanel.h"

#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QVBoxLayout>

namespace {

constexpr int kMaxLines = 20000;
}

OutputPanel::OutputPanel(QWidget *parent)
    : QWidget(parent)
{
    m_title = new QLabel(tr("Output"));
    m_title->setStyleSheet(QStringLiteral("font-weight: bold;"));

    m_stop = new QPushButton(tr("Stop"));
    m_stop->setToolTip(tr("Stop the program (Shift+F5)"));
    auto *clearButton = new QPushButton(tr("Clear"));
    auto *closeButton = new QPushButton(tr("×"));
    closeButton->setToolTip(tr("Hide the output"));
    closeButton->setFixedWidth(30);
    closeButton->setStyleSheet(QStringLiteral("padding: 4px 0;"));
    for (QPushButton *button : {m_stop, clearButton, closeButton}) {
        button->setFocusPolicy(Qt::NoFocus);
    }

    m_view = new QPlainTextEdit;
    m_view->setReadOnly(true);
    m_view->setMaximumBlockCount(kMaxLines);
    m_view->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    m_view->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

    m_input = new QLineEdit;
    m_input->setPlaceholderText(tr("Type input for the program and press Enter"));
    m_eof = new QPushButton(tr("End input"));
    m_eof->setToolTip(tr("Close the program's input (like Ctrl+D in a terminal)"));
    m_eof->setFocusPolicy(Qt::NoFocus);

    auto *header = new QHBoxLayout;
    header->addWidget(m_title, 1);
    header->addWidget(m_stop);
    header->addWidget(clearButton);
    header->addWidget(closeButton);

    auto *inputRow = new QHBoxLayout;
    inputRow->addWidget(m_input, 1);
    inputRow->addWidget(m_eof);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(4);
    layout->addLayout(header);
    layout->addWidget(m_view, 1);
    layout->addLayout(inputRow);

    connect(m_stop, &QPushButton::clicked, this, &OutputPanel::stopRequested);
    connect(clearButton, &QPushButton::clicked, this, &OutputPanel::clear);
    connect(closeButton, &QPushButton::clicked, this, &OutputPanel::closeRequested);
    connect(m_eof, &QPushButton::clicked, this, &OutputPanel::endOfInputRequested);
    connect(m_input, &QLineEdit::returnPressed, this, [this] {
        const QString line = m_input->text();
        m_input->clear();

        appendText(line + QLatin1Char('\n'), palette().color(QPalette::Highlight), false);
        emit inputSubmitted(line);
    });

    setRunning(false);
}

bool OutputPanel::isDark() const
{
    return palette().color(QPalette::Window).lightness() < 128;
}

void OutputPanel::appendOutput(const QString &text, bool isError)
{
    if (isError) {
        appendText(text, isDark() ? QColor("#E5736B") : QColor("#B3261E"), false);
    } else {
        appendText(text, palette().color(QPalette::Text), false);
    }
}

void OutputPanel::appendInfo(const QString &text)
{

    QTextCursor cursor(m_view->document());
    cursor.movePosition(QTextCursor::End);
    QString line = text + QLatin1Char('\n');
    if (cursor.positionInBlock() != 0) {
        line.prepend(QLatin1Char('\n'));
    }
    appendText(line, palette().color(QPalette::PlaceholderText), true);
}

void OutputPanel::appendText(const QString &text, const QColor &color, bool italic)
{

    QScrollBar *bar = m_view->verticalScrollBar();
    const bool atBottom = bar->value() >= bar->maximum() - 4;

    QTextCharFormat format;
    format.setForeground(color);
    format.setFontItalic(italic);
    QTextCursor cursor(m_view->document());
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(text, format);

    if (atBottom) {
        bar->setValue(bar->maximum());
    }
}

void OutputPanel::clear()
{
    m_view->clear();
}

void OutputPanel::setRunning(bool running)
{
    m_stop->setEnabled(running);
    m_input->setEnabled(running);
    m_eof->setEnabled(running);
    if (running) {
        m_input->setFocus();
    }
}

void OutputPanel::setTitle(const QString &title)
{
    m_title->setText(title);
}
