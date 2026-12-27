#pragma once

#include <QPlainTextEdit>
#include <QWidget>

class GlslHighlighter;
class QCheckBox;
class QCompleter;
class QLabel;
class ShaderBuilder;

// Pro-grade GLSL QPlainTextEdit code editor with line-number gutter, current-line highlight,
// error-line highlights, GlslHighlighter, QCompleter autocomplete, and forgiving live compile.
class GlslCodeEdit final : public QPlainTextEdit {
    Q_OBJECT

public:
    explicit GlslCodeEdit(QWidget *parent = nullptr);

    void setErrorLines(const QSet<int> &lines);
    void setCompleter(QCompleter *c);
    void jumpToLine(int oneBasedLine);

    int lineNumberAreaWidth() const;
    void lineNumberAreaPaintEvent(QPaintEvent *event);

protected:
    void resizeEvent(QResizeEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;
    bool event(QEvent *e) override;

signals:
    void editingFinished();

private slots:
    void updateLineNumberAreaWidth(int);
    void highlightCurrentAndErrorLines();
    void updateLineNumberArea(const QRect &rect, int dy);
    void insertCompletion(const QString &completion);

private:
    QString textUnderCursor() const;

    QWidget *m_gutter = nullptr;
    QCompleter *m_completer = nullptr;
    QSet<int> m_errorLines;
};

class ShaderEditorPanel : public QWidget {
    Q_OBJECT

public:
    explicit ShaderEditorPanel(ShaderBuilder *builder, QWidget *parent = nullptr);
    void jumpToLine(int oneBasedLine);
    void focusEditor();

private:
    void syncFromBuilder();
    void updateStatus();

    ShaderBuilder *m_builder = nullptr;
    GlslCodeEdit *m_edit = nullptr;
    GlslHighlighter *m_highlighter = nullptr;
    QCheckBox *m_autoCheck = nullptr;
    QLabel *m_statusLbl = nullptr;
    QLabel *m_cursorLbl = nullptr;
    bool m_syncing = false;
};
