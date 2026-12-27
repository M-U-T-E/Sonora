#pragma once

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>

// Native C++ GLSL + @annotation syntax highlighter attached directly to
// QPlainTextEdit::document() (zero WebEngine/Monaco bloat, crisp editing).
class GlslHighlighter : public QSyntaxHighlighter {
    Q_OBJECT

public:
    explicit GlslHighlighter(QTextDocument *parent = nullptr);

protected:
    void highlightBlock(const QString &text) override;

private:
    struct Rule {
        QRegularExpression pattern;
        QTextCharFormat format;
    };
    QVector<Rule> m_rules;
};
