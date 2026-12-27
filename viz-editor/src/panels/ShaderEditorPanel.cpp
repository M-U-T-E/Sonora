#include "ShaderEditorPanel.h"
#include "GlslHighlighter.h"
#include "ShaderBuilder.h"
#include "ui/StudioIcons.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QCompleter>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
#include <QSet>
#include <QStringListModel>
#include <QTextBlock>
#include <QVBoxLayout>
#include <algorithm>

namespace {
class LineNumberGutter final : public QWidget {
public:
    explicit LineNumberGutter(GlslCodeEdit *editor) : QWidget(editor), m_editor(editor) {}
    QSize sizeHint() const override { return { m_editor->lineNumberAreaWidth(), 0 }; }

protected:
    void paintEvent(QPaintEvent *e) override { m_editor->lineNumberAreaPaintEvent(e); }

private:
    GlslCodeEdit *m_editor = nullptr;
};
} // namespace

GlslCodeEdit::GlslCodeEdit(QWidget *parent)
    : QPlainTextEdit(parent) {
    m_gutter = new LineNumberGutter(this);
    setFont(QFont(QStringLiteral("Consolas"), 10));
    setTabStopDistance(fontMetrics().horizontalAdvance(QLatin1Char(' ')) * 4);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setStyleSheet(QStringLiteral(
        "QPlainTextEdit { background-color: #0d1017; color: #dbe4f3; border: none; "
        "selection-background-color: #244062; selection-color: #ffffff; }"));

    connect(this, &QPlainTextEdit::blockCountChanged, this, &GlslCodeEdit::updateLineNumberAreaWidth);
    connect(this, &QPlainTextEdit::updateRequest, this, &GlslCodeEdit::updateLineNumberArea);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, &GlslCodeEdit::highlightCurrentAndErrorLines);
    updateLineNumberAreaWidth(0);
    highlightCurrentAndErrorLines();
}

void GlslCodeEdit::setErrorLines(const QSet<int> &lines) {
    m_errorLines = lines;
    highlightCurrentAndErrorLines();
    m_gutter->update();
}

void GlslCodeEdit::setCompleter(QCompleter *c) {
    if (m_completer) disconnect(m_completer, nullptr, this, nullptr);
    m_completer = c;
    if (!m_completer) return;
    m_completer->setWidget(this);
    m_completer->setCompletionMode(QCompleter::PopupCompletion);
    m_completer->setCaseSensitivity(Qt::CaseInsensitive);
    connect(m_completer, QOverload<const QString &>::of(&QCompleter::activated),
            this, &GlslCodeEdit::insertCompletion);
}

void GlslCodeEdit::jumpToLine(int oneBasedLine) {
    const int target = std::clamp(oneBasedLine - 1, 0, std::max(0, blockCount() - 1));
    QTextCursor cur(document()->findBlockByNumber(target));
    setTextCursor(cur);
    centerCursor();
    setFocus();
}

int GlslCodeEdit::lineNumberAreaWidth() const {
    int digits = 2;
    int max = std::max(1, blockCount());
    while (max >= 10) { max /= 10; ++digits; }
    return 14 + fontMetrics().horizontalAdvance(QLatin1Char('9')) * digits;
}

void GlslCodeEdit::updateLineNumberAreaWidth(int) {
    setViewportMargins(lineNumberAreaWidth(), 0, 0, 0);
}

void GlslCodeEdit::updateLineNumberArea(const QRect &rect, int dy) {
    if (dy) m_gutter->scroll(0, dy);
    else m_gutter->update(0, rect.y(), m_gutter->width(), rect.height());
    if (rect.contains(viewport()->rect())) updateLineNumberAreaWidth(0);
}

void GlslCodeEdit::resizeEvent(QResizeEvent *e) {
    QPlainTextEdit::resizeEvent(e);
    const QRect cr = contentsRect();
    m_gutter->setGeometry(QRect(cr.left(), cr.top(), lineNumberAreaWidth(), cr.height()));
}

void GlslCodeEdit::highlightCurrentAndErrorLines() {
    QList<QTextEdit::ExtraSelection> extra;
    // Active line
    QTextEdit::ExtraSelection curSel;
    curSel.format.setBackground(QColor(255, 255, 255, 11));
    curSel.format.setProperty(QTextFormat::FullWidthSelection, true);
    curSel.cursor = textCursor();
    curSel.cursor.clearSelection();
    extra.append(curSel);

    // Compiler error lines
    for (int errLine : m_errorLines) {
        if (errLine < 1 || errLine > blockCount()) continue;
        QTextEdit::ExtraSelection es;
        es.format.setBackground(QColor(244, 63, 94, 48));
        es.format.setProperty(QTextFormat::FullWidthSelection, true);
        es.cursor = QTextCursor(document()->findBlockByNumber(errLine - 1));
        extra.append(es);
    }
    setExtraSelections(extra);
}

void GlslCodeEdit::lineNumberAreaPaintEvent(QPaintEvent *event) {
    QPainter p(m_gutter);
    p.fillRect(event->rect(), QColor(QStringLiteral("#0a0d13")));
    p.setPen(QColor(QStringLiteral("#1f2534")));
    p.drawLine(m_gutter->width() - 1, event->rect().top(), m_gutter->width() - 1, event->rect().bottom());

    QTextBlock block = firstVisibleBlock();
    int blockNum = block.blockNumber();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + qRound(blockBoundingRect(block).height());
    const int curLine = textCursor().blockNumber() + 1;

    while (block.isValid() && top <= event->rect().bottom()) {
        if (block.isVisible() && bottom >= event->rect().top()) {
            const int ln = blockNum + 1;
            const bool isErr = m_errorLines.contains(ln);
            if (isErr) {
                p.fillRect(0, top, m_gutter->width() - 1, fontMetrics().height(), QColor(244, 63, 94, 65));
                p.setPen(QColor(QStringLiteral("#ff6b8a")));
            } else if (ln == curLine) {
                p.setPen(QColor(QStringLiteral("#00e5ff")));
            } else {
                p.setPen(QColor(QStringLiteral("#515c73")));
            }
            p.drawText(0, top, m_gutter->width() - 7, fontMetrics().height(),
                       Qt::AlignRight | Qt::AlignVCenter, QString::number(ln));
        }
        block = block.next();
        top = bottom;
        bottom = top + qRound(blockBoundingRect(block).height());
        ++blockNum;
    }
}

QString GlslCodeEdit::textUnderCursor() const {
    QTextCursor tc = textCursor();
    tc.select(QTextCursor::WordUnderCursor);
    return tc.selectedText();
}

void GlslCodeEdit::insertCompletion(const QString &completion) {
    if (!m_completer || m_completer->widget() != this) return;
    QTextCursor tc = textCursor();
    const qsizetype extra = completion.length() - m_completer->completionPrefix().length();
    if (extra > 0) {
        tc.movePosition(QTextCursor::Left);
        tc.movePosition(QTextCursor::EndOfWord);
        tc.insertText(completion.right(extra));
        setTextCursor(tc);
    }
}

void GlslCodeEdit::focusOutEvent(QFocusEvent *e) {
    emit editingFinished();
    QPlainTextEdit::focusOutEvent(e);
}

bool GlslCodeEdit::event(QEvent *e) {
    // Keep Ctrl+Z / Ctrl+Y / Ctrl+Shift+Z local inside the GLSL editor so they
    // never fight the global StudioMainWindow Undo/Redo shortcuts.
    if (e->type() == QEvent::ShortcutOverride) {
        auto *ke = static_cast<QKeyEvent *>(e);
        if (ke->matches(QKeySequence::Undo) || ke->matches(QKeySequence::Redo)) {
            ke->accept();
            return true;
        }
    }
    return QPlainTextEdit::event(e);
}

void GlslCodeEdit::keyPressEvent(QKeyEvent *e) {
    if (m_completer && m_completer->popup()->isVisible()) {
        switch (e->key()) {
        case Qt::Key_Enter:
        case Qt::Key_Return:
        case Qt::Key_Escape:
        case Qt::Key_Tab:
        case Qt::Key_Backtab:
            e->ignore();
            return;
        default:
            break;
        }
    }

    const bool triggerShortcut = (e->modifiers() & Qt::ControlModifier) && e->key() == Qt::Key_J;
    if (e->key() == Qt::Key_Tab && !e->modifiers()) {
        insertPlainText(QStringLiteral("    "));
        return;
    }
    if (!triggerShortcut) QPlainTextEdit::keyPressEvent(e);

    if (!m_completer) return;
    const QString prefix = textUnderCursor();
    if (!triggerShortcut && prefix.length() < 2) {
        m_completer->popup()->hide();
        return;
    }
    if (prefix != m_completer->completionPrefix()) {
        m_completer->setCompletionPrefix(prefix);
        m_completer->popup()->setCurrentIndex(m_completer->completionModel()->index(0, 0));
    }
    QRect cr = cursorRect();
    cr.setWidth(m_completer->popup()->sizeHintForColumn(0) + m_completer->popup()->verticalScrollBar()->sizeHint().width() + 20);
    m_completer->complete(cr);
}

ShaderEditorPanel::ShaderEditorPanel(ShaderBuilder *builder, QWidget *parent)
    : QWidget(parent),
      m_builder(builder) {
    setObjectName(QStringLiteral("PanelSurface"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Top action bar
    auto *bar = new QFrame(this);
    bar->setObjectName(QStringLiteral("SubHeader"));
    auto *bl = new QHBoxLayout(bar);
    bl->setContentsMargins(6, 4, 6, 4);
    bl->setSpacing(5);

    auto *btnCompile = new QPushButton(StudioIcons::get(QStringLiteral("bolt"), QColor("#061018"), 13),
                                       QStringLiteral("Compile"), bar);
    btnCompile->setObjectName(QStringLiteral("PrimaryButton"));
    btnCompile->setToolTip(QStringLiteral("Compile GLSL to .qsb (Ctrl+Enter)"));
    bl->addWidget(btnCompile);

    m_autoCheck = new QCheckBox(QStringLiteral("Auto 250ms"), bar);
    m_autoCheck->setChecked(m_builder ? m_builder->autoCompile() : true);
    bl->addWidget(m_autoCheck);

    auto *btnParse = new QPushButton(QStringLiteral("Parse @param"), bar);
    bl->addWidget(btnParse);

    auto *btnReset = new QPushButton(QStringLiteral("Reset Shader"), bar);
    bl->addWidget(btnReset);

    auto *btnSpec = new QPushButton(QStringLiteral("Copy AI Spec"), bar);
    bl->addWidget(btnSpec);

    bl->addStretch();
    m_statusLbl = new QLabel(QStringLiteral("Ready"), bar);
    m_statusLbl->setObjectName(QStringLiteral("BadgeCyan"));
    bl->addWidget(m_statusLbl);
    root->addWidget(bar);

    m_edit = new GlslCodeEdit(this);
    m_highlighter = new GlslHighlighter(m_edit->document());

    // Context-aware GLSL autocomplete
    QStringList words = {
        "uTime", "uBeat", "uBass", "uMid", "uTreble", "uResolution", "uAccent", "uSecondary", "uBgColor",
        "uP0", "uP1", "uP2", "uP3", "uP4", "uP5", "uP6", "uP7",
        "uColor0", "uColor1", "uColor2", "uColor3",
        "uBands0", "uBands1", "uBands2", "uBands3", "uBands4", "uBands5", "uBands6", "uBands7",
        "uTex0", "uTex1", "iTime", "iResolution", "iMouse", "qt_TexCoord0", "fragColor",
        "hash21", "simplexNoise", "hsv2rgb", "rotate2D", "sdfCircle",
        "smoothstep", "mix", "clamp", "fract", "length", "normalize", "dot", "cross", "texture",
        "@param", "@range", "@label", "@group", "@color"
    };
    words.removeDuplicates();
    auto *completer = new QCompleter(new QStringListModel(words, this), this);
    completer->popup()->setStyleSheet(QStringLiteral(
        "QListView { background: #171b26; border: 1px solid #323b50; color: #dbe4f3; font-family: Consolas; }"));
    m_edit->setCompleter(completer);
    root->addWidget(m_edit, 1);

    // Bottom status bar
    auto *foot = new QFrame(this);
    foot->setStyleSheet(QStringLiteral("background: #0d1017; border-top: 1px solid #1e2433;"));
    auto *fl = new QHBoxLayout(foot);
    fl->setContentsMargins(8, 2, 8, 2);
    auto *hint = new QLabel(QStringLiteral("GLSL 440 · Vulkan/D3D11/Metal .qsb · Ctrl+J autocomplete · Forgiving fallback enabled"), foot);
    hint->setStyleSheet(QStringLiteral("color: #616d84; font-size: 10px;"));
    fl->addWidget(hint);
    fl->addStretch();
    m_cursorLbl = new QLabel(QStringLiteral("Ln 1, Col 1"), foot);
    m_cursorLbl->setStyleSheet(QStringLiteral("color: #8c98b0; font-family: Consolas; font-size: 10px;"));
    fl->addWidget(m_cursorLbl);
    root->addWidget(foot);

    connect(btnCompile, &QPushButton::clicked, this, [this]() {
        if (m_builder) m_builder->compileNow();
    });
    connect(m_autoCheck, &QCheckBox::toggled, this, [this](bool on) {
        if (m_builder) m_builder->setAutoCompile(on);
    });
    connect(btnParse, &QPushButton::clicked, this, [this]() {
        if (!m_builder) return;
        const int n = m_builder->parseAnnotationsFromCode();
        m_builder->logMessage(QStringLiteral("info"), QStringLiteral("Parsed %1 parameter(s) from GLSL annotations.").arg(n));
    });
    connect(btnReset, &QPushButton::clicked, this, [this]() {
        if (m_builder) m_builder->resetShaderCode();
    });
    connect(btnSpec, &QPushButton::clicked, this, [this]() {
        if (m_builder) {
            m_builder->copyAiSpec();
            m_builder->logMessage(QStringLiteral("info"), QStringLiteral("Copied SHADER_SPEC v2 to clipboard."));
        }
    });

    connect(m_edit, &QPlainTextEdit::textChanged, this, [this]() {
        if (m_syncing || !m_builder) return;
        m_builder->setGlslCode(m_edit->toPlainText());
    });
    connect(m_edit, &GlslCodeEdit::editingFinished, this, [this]() {
        if (m_builder) m_builder->flushPendingGlslHistory();
    });
    connect(m_edit, &QPlainTextEdit::cursorPositionChanged, this, [this]() {
        const auto c = m_edit->textCursor();
        m_cursorLbl->setText(QStringLiteral("Ln %1, Col %2").arg(c.blockNumber() + 1).arg(c.columnNumber() + 1));
    });

    if (m_builder) {
        connect(m_builder, &ShaderBuilder::codeChanged, this, &ShaderEditorPanel::syncFromBuilder);
        connect(m_builder, &ShaderBuilder::statusChanged, this, &ShaderEditorPanel::updateStatus);
        connect(m_builder, &ShaderBuilder::autoCompileChanged, this, [this]() {
            m_autoCheck->setChecked(m_builder->autoCompile());
        });
        syncFromBuilder();
        updateStatus();
    }
}

void ShaderEditorPanel::syncFromBuilder() {
    if (!m_builder) return;
    if (m_edit->toPlainText() == m_builder->glslCode()) return;
    m_syncing = true;
    const int pos = m_edit->textCursor().position();
    m_edit->setPlainText(m_builder->glslCode());
    QTextCursor c = m_edit->textCursor();
    c.setPosition(std::min(pos, static_cast<int>(m_edit->document()->characterCount()) - 1));
    m_edit->setTextCursor(c);
    m_syncing = false;
}

void ShaderEditorPanel::updateStatus() {
    if (!m_builder) return;
    m_statusLbl->setText(m_builder->statusText());
    const bool hasErr = !m_builder->errorText().isEmpty();
    m_statusLbl->setObjectName(hasErr ? QStringLiteral("BadgeAmber") : QStringLiteral("BadgeCyan"));
    m_statusLbl->style()->unpolish(m_statusLbl);
    m_statusLbl->style()->polish(m_statusLbl);

    QSet<int> errs;
    for (const QVariant &v : m_builder->errorItems()) {
        const int ln = v.toMap().value(QStringLiteral("line"), -1).toInt();
        if (ln > 0) errs.insert(ln);
    }
    m_edit->setErrorLines(errs);
}

void ShaderEditorPanel::jumpToLine(int oneBasedLine) {
    m_edit->jumpToLine(oneBasedLine);
}

void ShaderEditorPanel::focusEditor() {
    m_edit->setFocus();
}
