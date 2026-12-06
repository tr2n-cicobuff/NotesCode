#include "Highlighter.h"

#include <QSet>

namespace {

enum BlockState {
    Normal = 0,
    InFence = 1,
    InBlockComment = 2,
    InTripleDouble = 3,
    InTripleSingle = 4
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

std::optional<Highlighter::Language> Highlighter::languageForSuffix(const QString &suffix)
{
    static const QSet<QString> cpp = {"c", "h", "cpp", "cc", "cxx", "hpp", "hh", "hxx"};
    if (suffix == QLatin1String("md") || suffix == QLatin1String("markdown")) {
        return Language::Markdown;
    }
    if (cpp.contains(suffix)) {
        return Language::Cpp;
    }
    if (suffix == QLatin1String("py") || suffix == QLatin1String("pyw")) {
        return Language::Python;
    }
    if (suffix == QLatin1String("java")) {
        return Language::Java;
    }
    return std::nullopt;
}

QString Highlighter::lineCommentPrefix(Language language)
{
    switch (language) {
    case Language::Cpp:
    case Language::Java:
        return QStringLiteral("//");
    case Language::Python:
        return QStringLiteral("#");
    case Language::Markdown:
        break;
    }
    return QString();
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
    case Language::Cpp:
    case Language::Python:
    case Language::Java:
        buildCodeRules();
        break;
    }
}

void Highlighter::buildMarkdownRules()
{

    const QColor heading = m_dark ? QColor("#7CC796") : QColor("#2F6B4F");
    const QColor code = m_dark ? QColor("#E6B673") : QColor("#9A5B13");
    const QColor codeBackground = m_dark ? QColor("#262B2E") : QColor("#F0EEE6");
    const QColor link = m_dark ? QColor("#7FB0E8") : QColor("#2B6CB0");
    const QColor quote = m_dark ? QColor("#8A9A90") : QColor("#6B7B6E");
    const QColor marker = m_dark ? QColor("#4FA36B") : QColor("#5E8561");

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

void Highlighter::buildCodeRules()
{

    const QColor keyword = m_dark ? QColor("#C792EA") : QColor("#8A3FA0");
    const QColor type = m_dark ? QColor("#7FB0E8") : QColor("#2B6CB0");
    const QColor number = m_dark ? QColor("#E6B673") : QColor("#9A5B13");
    const QColor preproc = m_dark ? QColor("#E5C07B") : QColor("#9A5B13");
    const QColor function = m_dark ? QColor("#DCDCAA") : QColor("#6B4E16");
    const QColor string = m_dark ? QColor("#8FD0A0") : QColor("#2F7A4A");
    const QColor comment = m_dark ? QColor("#7F8A84") : QColor("#7B857E");

    m_stringFormat = makeFormat(string);
    m_commentFormat = makeFormat(comment, false, true);

    QStringList keywords;
    QStringList types;
    switch (m_language) {
    case Language::Cpp:
        keywords = {"alignas", "alignof", "and", "asm", "break", "case", "catch", "class", "const",
                    "constexpr", "const_cast", "continue", "decltype", "default", "delete", "do",
                    "dynamic_cast", "else", "enum", "explicit", "export", "extern", "false", "final",
                    "for", "friend", "goto", "if", "inline", "mutable", "namespace", "new", "noexcept",
                    "not", "nullptr", "operator", "or", "override", "private", "protected", "public",
                    "register", "reinterpret_cast", "return", "sizeof", "static", "static_assert",
                    "static_cast", "struct", "switch", "template", "this", "throw", "true", "try",
                    "typedef", "typeid", "typename", "union", "using", "virtual", "volatile", "while"};
        types = {"auto", "bool", "char", "double", "float", "int", "long", "short", "signed",
                 "unsigned", "void", "size_t", "int8_t", "int16_t", "int32_t", "int64_t", "uint8_t",
                 "uint16_t", "uint32_t", "uint64_t", "wchar_t", "string", "vector", "map"};
        break;
    case Language::Python:
        keywords = {"and", "as", "assert", "async", "await", "break", "class", "continue", "def", "del",
                    "elif", "else", "except", "finally", "for", "from", "global", "if", "import", "in",
                    "is", "lambda", "nonlocal", "not", "or", "pass", "raise", "return", "try", "while",
                    "with", "yield", "True", "False", "None", "match", "case"};
        types = {"self", "cls", "int", "str", "float", "bool", "list", "dict", "set", "tuple", "bytes",
                 "print", "len", "range", "open", "input", "type", "isinstance", "enumerate", "zip",
                 "map", "filter", "sorted", "sum", "min", "max", "abs"};
        break;
    case Language::Java:
        keywords = {"abstract", "assert", "break", "case", "catch", "class", "const", "continue",
                    "default", "do", "else", "enum", "extends", "final", "finally", "for", "goto",
                    "if", "implements", "import", "instanceof", "interface", "native", "new", "package",
                    "private", "protected", "public", "record", "return", "static", "strictfp",
                    "super", "switch", "synchronized", "this", "throw", "throws", "transient", "try",
                    "var", "volatile", "while", "true", "false", "null"};
        types = {"boolean", "byte", "char", "double", "float", "int", "long", "short", "void", "String",
                 "Object", "Integer", "Long", "Double", "Boolean", "List", "ArrayList", "Map",
                 "HashMap", "Set", "HashSet", "System", "Math"};
        break;
    case Language::Markdown:
        return;
    }

    auto add = [this](const QString &pattern, const QTextCharFormat &format) {
        m_rules.push_back({QRegularExpression(pattern), format});
    };
    auto wordList = [](const QStringList &words) {
        return QStringLiteral("\\b(?:") + words.join(QLatin1Char('|')) + QStringLiteral(")\\b");
    };

    add(QStringLiteral("\\b[A-Z][A-Za-z0-9_]*\\b"), makeFormat(type));

    add(QStringLiteral("\\b[A-Za-z_][A-Za-z0-9_]*(?=\\s*\\()"), makeFormat(function));

    add(QStringLiteral("\\b(?:0[xX][0-9a-fA-F_']+|0[bB][01_']+|\\d[\\d_']*(?:\\.\\d[\\d_]*)?(?:[eE][+-]?\\d+)?)[uUlLfFjJ]*\\b"),
        makeFormat(number));
    add(wordList(types), makeFormat(type));
    add(wordList(keywords), makeFormat(keyword, true));

    if (m_language == Language::Cpp) {

        add(QStringLiteral("^\\s*#\\s*\\w+"), makeFormat(preproc, true));

        add(QStringLiteral("^\\s*#\\s*include\\s*(<[^>\\n]*>)"), makeFormat(string));
    } else if (m_language == Language::Java) {
        add(QStringLiteral("@[A-Za-z_][A-Za-z0-9_.]*"), makeFormat(preproc));
    } else if (m_language == Language::Python) {
        add(QStringLiteral("^\\s*@[A-Za-z_][A-Za-z0-9_.]*"), makeFormat(preproc));
    }
}

void Highlighter::highlightCode(const QString &text)
{

    for (const Rule &rule : std::as_const(m_rules)) {
        QRegularExpressionMatchIterator matches = rule.pattern.globalMatch(text);
        while (matches.hasNext()) {
            const QRegularExpressionMatch match = matches.next();
            setFormat(match.capturedStart(), match.capturedLength(), rule.format);
        }
    }

    const bool python = m_language == Language::Python;
    const QString lineComment = lineCommentPrefix(m_language);
    const int n = text.size();

    int state = previousBlockState();
    if (state != InBlockComment && state != InTripleDouble && state != InTripleSingle) {
        state = Normal;
    }

    int i = 0;
    int start = 0;
    while (i < n) {
        if (state == Normal) {
            const QChar c = text[i];
            if (text.mid(i, lineComment.size()) == lineComment) {
                setFormat(i, n - i, m_commentFormat);
                i = n;
            } else if (!python && text.mid(i, 2) == QLatin1String("/*")) {
                state = InBlockComment;
                start = i;
                i += 2;
            } else if (python && text.mid(i, 3) == QLatin1String("\"\"\"")) {
                state = InTripleDouble;
                start = i;
                i += 3;
            } else if (python && text.mid(i, 3) == QLatin1String("\'\'\'")) {
                state = InTripleSingle;
                start = i;
                i += 3;
            } else if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {

                if (c == QLatin1Char('\'') && m_language == Language::Cpp && i > 0 && i + 1 < n
                    && text[i - 1].isDigit() && text[i + 1].isDigit()) {
                    ++i;
                    continue;
                }

                int j = i + 1;
                while (j < n && text[j] != c) {
                    if (text[j] == QLatin1Char('\\')) {
                        ++j;
                    }
                    ++j;
                }
                const int end = qMin(j + 1, n);
                setFormat(i, end - i, m_stringFormat);
                i = end;
            } else {
                ++i;
            }
        } else if (state == InBlockComment) {
            const int end = text.indexOf(QLatin1String("*/"), i);
            if (end < 0) {
                setFormat(start, n - start, m_commentFormat);
                i = n;
            } else {
                setFormat(start, end + 2 - start, m_commentFormat);
                i = end + 2;
                state = Normal;
            }
        } else {
            const QLatin1String delimiter(state == InTripleDouble ? "\"\"\"" : "\'\'\'");
            const int end = text.indexOf(delimiter, i);
            if (end < 0) {
                setFormat(start, n - start, m_stringFormat);
                i = n;
            } else {
                setFormat(start, end + 3 - start, m_stringFormat);
                i = end + 3;
                state = Normal;
            }
        }
    }

    setCurrentBlockState(state);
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
    if (m_language != Language::Markdown) {
        highlightCode(text);
        return;
    }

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
