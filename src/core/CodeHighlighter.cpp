#include "core/CodeHighlighter.h"

#include "core/NoteDocument.h"

#include <QColor>
#include <QStringList>
#include <QTextBlock>
#include <QTextDocument>

namespace {

// Keywords of C/C++, C#, Java, JavaScript/TypeScript, Python, Go, Rust, SQL and shell, in one list: a note's code
// block has no language attached, and these words are code-like in all of them.
const QStringList kKeywords = {
    QStringLiteral("abstract"), QStringLiteral("and"), QStringLiteral("as"), QStringLiteral("async"),
    QStringLiteral("auto"), QStringLiteral("await"), QStringLiteral("bool"), QStringLiteral("break"),
    QStringLiteral("case"), QStringLiteral("catch"), QStringLiteral("char"), QStringLiteral("class"),
    QStringLiteral("const"), QStringLiteral("constexpr"), QStringLiteral("continue"), QStringLiteral("def"),
    QStringLiteral("default"), QStringLiteral("delete"), QStringLiteral("do"), QStringLiteral("double"),
    QStringLiteral("elif"), QStringLiteral("else"), QStringLiteral("enum"), QStringLiteral("except"),
    QStringLiteral("export"), QStringLiteral("extends"), QStringLiteral("false"), QStringLiteral("False"),
    QStringLiteral("final"), QStringLiteral("finally"), QStringLiteral("float"), QStringLiteral("fn"),
    QStringLiteral("for"), QStringLiteral("from"), QStringLiteral("func"), QStringLiteral("function"),
    QStringLiteral("go"), QStringLiteral("if"), QStringLiteral("impl"), QStringLiteral("implements"),
    QStringLiteral("import"), QStringLiteral("in"), QStringLiteral("include"), QStringLiteral("int"),
    QStringLiteral("interface"), QStringLiteral("is"), QStringLiteral("lambda"), QStringLiteral("let"),
    QStringLiteral("long"), QStringLiteral("match"), QStringLiteral("mut"), QStringLiteral("namespace"),
    QStringLiteral("new"), QStringLiteral("None"), QStringLiteral("not"), QStringLiteral("null"),
    QStringLiteral("nullptr"), QStringLiteral("or"), QStringLiteral("override"), QStringLiteral("package"),
    QStringLiteral("private"), QStringLiteral("protected"), QStringLiteral("pub"), QStringLiteral("public"),
    QStringLiteral("raise"), QStringLiteral("return"), QStringLiteral("self"), QStringLiteral("SELECT"),
    QStringLiteral("FROM"), QStringLiteral("WHERE"), QStringLiteral("JOIN"), QStringLiteral("INSERT"),
    QStringLiteral("UPDATE"), QStringLiteral("static"), QStringLiteral("struct"), QStringLiteral("super"),
    QStringLiteral("switch"), QStringLiteral("template"), QStringLiteral("then"), QStringLiteral("this"),
    QStringLiteral("throw"), QStringLiteral("true"), QStringLiteral("True"), QStringLiteral("try"),
    QStringLiteral("type"), QStringLiteral("typedef"), QStringLiteral("typename"), QStringLiteral("undefined"),
    QStringLiteral("unsigned"), QStringLiteral("use"), QStringLiteral("using"), QStringLiteral("var"),
    QStringLiteral("virtual"), QStringLiteral("void"), QStringLiteral("while"), QStringLiteral("with"),
    QStringLiteral("yield"), QStringLiteral("fi"), QStringLiteral("done"), QStringLiteral("echo"),
};

QTextCharFormat colored(const QColor& color, bool bold = false) {
    QTextCharFormat format;
    format.setForeground(color);
    if (bold) {
        format.setFontWeight(QFont::Bold);
    }
    return format;
}

// Regexes are the tool QSyntaxHighlighter is built around; each names one token kind.
const QRegularExpression kNumber(QStringLiteral(R"(\b(?:0x[0-9A-Fa-f]+|\d+(?:\.\d+)?)\b)"));
const QRegularExpression kString(QStringLiteral(R"("(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*'|`[^`]*`)"));
// "//" anywhere, "#" and "--" only at the start of a line or after whitespace (so "a#b" and "x--" stay code).
const QRegularExpression kLineComment(QStringLiteral(R"(//.*$|(?:^|(?<=\s))(?:#|--\s).*$)"));
const QRegularExpression kBlockCommentStart(QStringLiteral(R"(/\*)"));
const QRegularExpression kBlockCommentEnd(QStringLiteral(R"(\*/)"));

} // namespace

CodeHighlighter::CodeHighlighter(QTextDocument* document) : QSyntaxHighlighter(document) {
    m_rules.append({QRegularExpression(QStringLiteral("\\b(?:%1)\\b").arg(kKeywords.join(u'|'))),
                    colored(QColor(0xA6, 0x26, 0xA4), true)});
    m_rules.append({kNumber, colored(QColor(0x98, 0x68, 0x01))});
    m_rules.append({kString, colored(QColor(0x50, 0xA1, 0x4F))});
    m_commentFormat = colored(QColor(0x8A, 0x8F, 0x98));
    m_commentFormat.setFontItalic(true);
    m_rules.append({kLineComment, m_commentFormat});
}

bool CodeHighlighter::isCodeBlock(const QTextBlock& block) {
    return NoteDocument::isCodeBlock(block);
}

void CodeHighlighter::highlightBlock(const QString& text) {
    if (!isCodeBlock(currentBlock())) {
        setCurrentBlockState(Normal);
        return;
    }
    for (const Rule& rule : std::as_const(m_rules)) {
        auto matches = rule.pattern.globalMatch(text);
        while (matches.hasNext()) {
            const QRegularExpressionMatch match = matches.next();
            setFormat(static_cast<int>(match.capturedStart()), static_cast<int>(match.capturedLength()), rule.format);
        }
    }

    // /* ... */ may run over several lines of one code block.
    setCurrentBlockState(Normal);
    qsizetype start = 0;
    if (previousBlockState() != InBlockComment) {
        start = text.indexOf(kBlockCommentStart);
    }
    while (start >= 0) {
        const QRegularExpressionMatch end = kBlockCommentEnd.match(text, start);
        qsizetype length = 0;
        if (end.hasMatch()) {
            length = end.capturedEnd() - start;
        } else {
            setCurrentBlockState(InBlockComment);
            length = text.size() - start;
        }
        setFormat(static_cast<int>(start), static_cast<int>(length), m_commentFormat);
        start = text.indexOf(kBlockCommentStart, start + length);
    }
}
