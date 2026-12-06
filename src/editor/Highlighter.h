#pragma once

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>
#include <optional>

class Highlighter : public QSyntaxHighlighter
{
public:
    enum class Language {
        Markdown,
        Cpp,
        Python,
        Java
    };

    static std::optional<Language> languageForSuffix(const QString &suffix);

    static QString lineCommentPrefix(Language language);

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
    void buildCodeRules();

    void highlightCode(const QString &text);

    bool highlightMarkdownFence(const QString &text);

    Language m_language;
    bool m_dark;
    QVector<Rule> m_rules;
    QTextCharFormat m_fenceFormat;
    QTextCharFormat m_codeBlockFormat;
    QTextCharFormat m_stringFormat;
    QTextCharFormat m_commentFormat;
};
