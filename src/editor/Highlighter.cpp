#include "Highlighter.h"

namespace {

enum BlockState {
    Normal = 0,
    InFence = 1
};

QTextCharFormat makeFormat(const QColor &color, bool bold = false, bool italic = false)
{
    QTextCharFormat format;
    if (color.isValid()) {
        format.setForeground(color);
    }
    if (bold) {
        format.setFontWeight(QFont::Bold);
    }
    format.setFontItalic(italic);
    return format;
}

}

Highlighter::Highlighter(QTextDocument *document, Language language, bool darkMode)
    : QSyntaxHighlighter(document)
    , m_language(language)
    , m_dark(darkMode)
{
    buildRules();
}

void Highlighter::setDarkMode(bool dark)
{
    if (dark == m_dark) {
        return;
    }
    m_dark = dark;
    buildRules();
    rehighlight();
}

void Highlighter::buildRules()
{
    m_rules.clear();
    switch (m_language) {
    case Language::Markdown:
        buildMarkdownRules();
        break;
    }
}

void Highlighter::buildMarkdownRules()
{

    const QColor heading = m_dark ? QColor("#8FD3A8") : QColor("#2F6B4F");
    const QColor code = m_dark ? QColor("#E6B673") : QColor("#9A5B13");
    const QColor codeBackground = m_dark ? QColor("#262B2E") : QColor("#F0EEE6");
    const QColor link = m_dark ? QColor("#7FB0E8") : QColor("#2B6CB0");
    const QColor quote = m_dark ? QColor("#8A9A90") : QColor("#6B7B6E");
    const QColor marker = m_dark ? QColor("#6FBF8A") : QColor("#5E8561");

    QTextCharFormat codeFormat = makeFormat(code);
    codeFormat.setBackground(codeBackground);

    QTextCharFormat linkFormat = makeFormat(link);
    linkFormat.setFontUnderline(true);

    m_fenceFormat = makeFormat(quote);
    m_codeBlockFormat = codeFormat;

    auto add = [this](const QString &pattern, const QTextCharFormat &format) {
        m_rules.push_back({QRegularExpression(pattern), format});
    };

    add(QStringLiteral("^#{1,6}\\s.*$"), makeFormat(heading, true));

    add(QStringLiteral("^\\s*>.*$"), makeFormat(quote, false, true));

    add(QStringLiteral("^\\s*(?:-{3,}|\\*{3,}|_{3,})\\s*$"), makeFormat(quote));

    add(QStringLiteral("^\\s*(?:[-*+]|\\d+[.)])\\s"), makeFormat(marker, true));

    add(QStringLiteral("^\\s*[-*+]\\s\\[[ xX]\\]"), makeFormat(marker, true));

    add(QStringLiteral("\\*\\*[^*\\n]+\\*\\*|__[^_\\n]+__"), makeFormat(QColor(), true));

    add(QStringLiteral("(?<![*\\w])\\*(?!\\s)[^*\\n]+?\\*(?![*\\w])|(?<!\\w)_(?!\\s)[^_\\n]+?_(?!\\w)"),
        makeFormat(QColor(), false, true));

    add(QStringLiteral("\\[\\[[^\\]\\n]+\\]\\]|\\[[^\\]\\n]+\\]\\([^)\\n]*\\)"), linkFormat);

    add(QStringLiteral("`[^`\\n]+`"), codeFormat);
}

bool Highlighter::highlightMarkdownFence(const QString &text)
{

    const bool wasInFence = previousBlockState() == InFence;
    const QString trimmed = text.trimmed();
    const bool isFenceLine = trimmed.startsWith(QLatin1String("```")) || trimmed.startsWith(QLatin1String("~~~"));

    if (isFenceLine) {
        setFormat(0, text.length(), m_fenceFormat);

        setCurrentBlockState(wasInFence ? Normal : InFence);
        return true;
    }
    if (wasInFence) {
        setFormat(0, text.length(), m_codeBlockFormat);
        setCurrentBlockState(InFence);
        return true;
    }
    setCurrentBlockState(Normal);
    return false;
}

void Highlighter::highlightBlock(const QString &text)
{
    if (m_language == Language::Markdown && highlightMarkdownFence(text)) {
        return;
    }

    for (const Rule &rule : std::as_const(m_rules)) {
        QRegularExpressionMatchIterator matches = rule.pattern.globalMatch(text);
        while (matches.hasNext()) {
            const QRegularExpressionMatch match = matches.next();
            setFormat(match.capturedStart(), match.capturedLength(), rule.format);
        }
    }
}
