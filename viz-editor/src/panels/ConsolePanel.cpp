#include "ConsolePanel.h"
#include "ShaderBuilder.h"
#include "ui/StudioIcons.h"

#include <QHBoxLayout>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

ConsolePanel::ConsolePanel(ShaderBuilder *builder, QWidget *parent)
    : QWidget(parent),
      m_builder(builder) {
    setObjectName(QStringLiteral("PanelSurface"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *bar = new QFrame(this);
    bar->setObjectName(QStringLiteral("SubHeader"));
    auto *bl = new QHBoxLayout(bar);
    bl->setContentsMargins(6, 4, 6, 4);
    bl->setSpacing(4);

    m_fAll = new QPushButton(QStringLiteral("All"), bar);
    m_fErr = new QPushButton(QStringLiteral("Errors"), bar);
    m_fInfo = new QPushButton(QStringLiteral("Info"), bar);
    for (auto *b : { m_fAll, m_fErr, m_fInfo }) {
        b->setCheckable(true);
        b->setFixedHeight(22);
    }
    m_fAll->setChecked(true);
    bl->addWidget(m_fAll);
    bl->addWidget(m_fErr);
    bl->addWidget(m_fInfo);
    bl->addStretch();

    auto *btnClear = new QPushButton(StudioIcons::get(QStringLiteral("clear"), QColor("#cbd5e1"), 12),
                                     QStringLiteral("Clear"), bar);
    bl->addWidget(btnClear);
    root->addWidget(bar);

    m_list = new QListWidget(this);
    m_list->setStyleSheet(QStringLiteral(
        "QListWidget { border: none; font-family: Consolas; font-size: 11px; padding: 4px; }"));
    root->addWidget(m_list, 1);

    auto setFilter = [this](const QString &f) {
        m_filter = f;
        m_fAll->setChecked(f == QLatin1String("all"));
        m_fErr->setChecked(f == QLatin1String("error"));
        m_fInfo->setChecked(f == QLatin1String("info"));
        refresh();
    };
    connect(m_fAll, &QPushButton::clicked, this, [setFilter]() { setFilter(QStringLiteral("all")); });
    connect(m_fErr, &QPushButton::clicked, this, [setFilter]() { setFilter(QStringLiteral("error")); });
    connect(m_fInfo, &QPushButton::clicked, this, [setFilter]() { setFilter(QStringLiteral("info")); });
    connect(btnClear, &QPushButton::clicked, this, [this]() {
        if (m_builder) m_builder->clearConsole();
    });
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        if (!it) return;
        const int ln = it->data(Qt::UserRole).toInt();
        if (ln > 0) emit jumpToShaderLine(ln);
    });

    if (m_builder) {
        connect(m_builder, &ShaderBuilder::consoleChanged, this, &ConsolePanel::refresh);
        connect(m_builder, &ShaderBuilder::statusChanged, this, &ConsolePanel::refresh);
        refresh();
    }
}

void ConsolePanel::refresh() {
    if (!m_builder) return;
    m_list->clear();

    // Live clickable GLSL compiler error items first
    if (m_filter == QLatin1String("all") || m_filter == QLatin1String("error")) {
        for (const QVariant &v : m_builder->errorItems()) {
            const QVariantMap m = v.toMap();
            const int ln = m.value(QStringLiteral("line"), -1).toInt();
            const QString msg = m.value(QStringLiteral("message")).toString();
            const QString label = ln > 0 ? QStringLiteral("[GLSL Line %1]  %2").arg(ln).arg(msg) : msg;
            auto *it = new QListWidgetItem(StudioIcons::get(QStringLiteral("error"), QColor("#f43f5e"), 13), label, m_list);
            it->setForeground(QColor(QStringLiteral("#fda4af")));
            it->setData(Qt::UserRole, ln);
            if (ln > 0) it->setToolTip(QStringLiteral("Click to jump to line %1 in GLSL Shader Editor").arg(ln));
        }
    }

    for (const QVariant &v : m_builder->consoleLogs()) {
        const QVariantMap m = v.toMap();
        const QString lvl = m.value(QStringLiteral("level")).toString().toLower();
        if (m_filter != QLatin1String("all") && lvl != m_filter) continue;
        const QString text = m.value(QStringLiteral("text")).toString();
        const QString ts = m.value(QStringLiteral("time")).toString();
        const QString icon = (lvl == QLatin1String("error")) ? QStringLiteral("error")
                             : (lvl == QLatin1String("warn") ? QStringLiteral("warn") : QStringLiteral("info"));
        const QColor col = (lvl == QLatin1String("error")) ? QColor("#f43f5e")
                           : (lvl == QLatin1String("warn") ? QColor("#f59e0b") : QColor("#38bdf8"));
        auto *it = new QListWidgetItem(StudioIcons::get(icon, col, 13),
                                       ts.isEmpty() ? text : QStringLiteral("[%1]  %2").arg(ts, text), m_list);
        it->setForeground(lvl == QLatin1String("error") ? QColor("#fda4af") : QColor("#b8c2d6"));
    }
    m_list->scrollToBottom();
}
