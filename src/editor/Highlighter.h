#pragma once

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>

class Highlighter : public QSyntaxHighlighter
{
public:
    enum class Language {
        Markdown
    };

    Highlighter(QTextDocument *document, Language language, bool darkMode);

    void setDarkMode(bool dark);

protected:

    void highlightBlock(const QString &text) override;

private:

    struct Rule {
        QRegularExpression pattern;
        QTextCharFormat format;
    };

    void buildRules();
    void buildMarkdownRules();

    bool highlightMarkdownFence(const QString &text);

    Language m_language;
    bool m_dark;
    QVector<Rule> m_rules;
    QTextCharFormat m_fenceFormat;
    QTextCharFormat m_codeBlockFormat;
};
