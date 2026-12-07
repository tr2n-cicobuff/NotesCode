#include "FindBar.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "editor/TextEditor.h"

FindBar::FindBar(QWidget *parent)
    : QWidget(parent)
{
    m_find = new QLineEdit;
    m_find->setPlaceholderText(tr("Find"));
    m_find->setClearButtonEnabled(true);

    m_replace = new QLineEdit;
    m_replace->setPlaceholderText(tr("Replace with"));
    m_replace->setClearButtonEnabled(true);

    m_case = new QCheckBox(tr("Aa"));
    m_case->setToolTip(tr("Match case"));
    m_word = new QCheckBox(tr("Word"));
    m_word->setToolTip(tr("Whole words only"));

    auto *previous = new QPushButton(tr("↑"));
    previous->setToolTip(tr("Previous match (Shift+F3)"));
    auto *next = new QPushButton(tr("↓"));
    next->setToolTip(tr("Next match (F3)"));
    auto *closeButton = new QPushButton(tr("×"));
    closeButton->setToolTip(tr("Close (Esc)"));
    for (QPushButton *button : {previous, next, closeButton}) {
        button->setFixedWidth(30);

        button->setStyleSheet(QStringLiteral("padding: 4px 0;"));
        button->setFocusPolicy(Qt::NoFocus);
    }

    m_status = new QLabel;
    m_status->setMinimumWidth(80);
    m_status->setEnabled(false);

    m_replaceButton = new QPushButton(tr("Replace"));
    m_replaceAllButton = new QPushButton(tr("Replace all"));

    auto *top = new QHBoxLayout;
    top->addWidget(m_find, 1);
    top->addWidget(m_case);
    top->addWidget(m_word);
    top->addWidget(previous);
    top->addWidget(next);
    top->addWidget(m_status);
    top->addWidget(closeButton);

    auto *bottom = new QHBoxLayout;
    bottom->addWidget(m_replace, 1);
    bottom->addWidget(m_replaceButton);
    bottom->addWidget(m_replaceAllButton);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(4);
    layout->addLayout(top);
    layout->addLayout(bottom);

    connect(m_find, &QLineEdit::textChanged, this, &FindBar::onQueryChanged);
    connect(m_find, &QLineEdit::returnPressed, this, [this] { findNext(true); });
    connect(m_case, &QCheckBox::toggled, this, &FindBar::onQueryChanged);
    connect(m_word, &QCheckBox::toggled, this, &FindBar::onQueryChanged);
    connect(next, &QPushButton::clicked, this, [this] { findNext(true); });
    connect(previous, &QPushButton::clicked, this, [this] { findNext(false); });
    connect(closeButton, &QPushButton::clicked, this, &FindBar::close);
    connect(m_replaceButton, &QPushButton::clicked, this, &FindBar::onReplace);
    connect(m_replaceAllButton, &QPushButton::clicked, this, &FindBar::onReplaceAll);
    connect(m_replace, &QLineEdit::returnPressed, this, &FindBar::onReplace);

    setTabOrder(m_find, m_replace);
    setTabOrder(m_replace, m_case);

    setReplaceVisible(false);
    hide();
}

QTextDocument::FindFlags FindBar::flags() const
{
    QTextDocument::FindFlags result;
    if (m_case->isChecked()) {
        result |= QTextDocument::FindCaseSensitively;
    }
    if (m_word->isChecked()) {
        result |= QTextDocument::FindWholeWords;
    }
    return result;
}

void FindBar::setReplaceVisible(bool visible)
{
    m_replace->setVisible(visible);
    m_replaceButton->setVisible(visible);
    m_replaceAllButton->setVisible(visible);
}

void FindBar::open(bool replace)
{
    if (!m_editor) {
        return;
    }

    const QTextCursor cursor = m_editor->textCursor();
    if (cursor.hasSelection() && !cursor.selectedText().contains(QChar::ParagraphSeparator)) {
        m_find->setText(cursor.selectedText());
    }
    setReplaceVisible(replace);
    show();
    m_find->setFocus();
    m_find->selectAll();
    applyToEditor();
}

void FindBar::close()
{
    hide();
    if (m_editor) {
        m_editor->setSearch(QString(), {});
        m_editor->setFocus();
    }
}

void FindBar::setEditor(TextEditor *editor)
{
    if (m_editor == editor) {
        return;
    }
    if (m_editor) {
        disconnect(m_editor, nullptr, this, nullptr);
        m_editor->setSearch(QString(), {});
    }
    m_editor = editor;
    if (!m_editor) {
        hide();
        return;
    }
    connect(m_editor, &TextEditor::searchChanged, this, &FindBar::updateStatus);
    if (isVisible()) {
        applyToEditor();
    }
}

void FindBar::applyToEditor()
{
    if (!m_editor) {
        return;
    }
    m_editor->setSearch(m_find->text(), flags());
    updateStatus();
}

void FindBar::onQueryChanged()
{
    applyToEditor();
    if (m_editor && !m_find->text().isEmpty()) {
        m_editor->findFromSelectionStart();
        m_find->setFocus();
    }
}

void FindBar::findNext(bool forward)
{
    if (!m_editor) {
        return;
    }
    if (!isVisible()) {
        open(false);
        return;
    }
    if (!m_editor->findNext(forward)) {
        updateStatus();
    }
}

void FindBar::updateStatus()
{
    if (!m_editor || m_find->text().isEmpty()) {
        m_status->clear();
        return;
    }
    const int count = m_editor->matchCount();
    if (count == 0) {
        m_status->setText(tr("No results"));
    } else if (m_editor->matchCountCapped()) {
        m_status->setText(tr("%1+ matches").arg(count));
    } else {
        m_status->setText(count == 1 ? tr("1 match") : tr("%1 matches").arg(count));
    }
}

void FindBar::onReplace()
{
    if (m_editor) {
        m_editor->replaceCurrent(m_replace->text());
    }
}

void FindBar::onReplaceAll()
{
    if (!m_editor) {
        return;
    }
    const int count = m_editor->replaceAll(m_replace->text());
    m_status->setText(tr("Replaced %1").arg(count));
}

void FindBar::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        close();
        return;
    }

    if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        && (event->modifiers() & Qt::ShiftModifier) && m_find->hasFocus()) {
        findNext(false);
        return;
    }
    QWidget::keyPressEvent(event);
}
