#pragma once

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>

class QTextBlock;

// Colours code in "Monospaced" blocks (ADR 0004): keywords of the common languages, strings, numbers and comments.
// Display only: the colours are layout formats, never saved into the note. Other text is left alone.
class CodeHighlighter final : public QSyntaxHighlighter {
    Q_OBJECT

public:
    explicit CodeHighlighter(QTextDocument* document);

    static bool isCodeBlock(const QTextBlock& block);

protected:
    void highlightBlock(const QString& text) override;

private:
    enum BlockState { Normal = 0, InBlockComment = 1 };

    struct Rule {
        QRegularExpression pattern;
        QTextCharFormat format;
    };

    QList<Rule> m_rules;
    QTextCharFormat m_commentFormat;
};
