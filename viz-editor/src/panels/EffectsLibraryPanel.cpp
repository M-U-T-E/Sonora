#include "EffectsLibraryPanel.h"
#include "ShaderBuilder.h"
#include "ShaderCatalog.h"
#include "ui/StudioIcons.h"
#include "widgets/CollapsibleSection.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

EffectsLibraryPanel::EffectsLibraryPanel(ShaderBuilder *builder, QWidget *parent)
    : QWidget(parent),
      m_builder(builder) {
    setObjectName(QStringLiteral("PanelSurface"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *bar = new QFrame(this);
    bar->setObjectName(QStringLiteral("SubHeader"));
    auto *bl = new QHBoxLayout(bar);
    bl->setContentsMargins(8, 5, 8, 5);
    bl->setSpacing(6);
    m_search = new QLineEdit(bar);
    m_search->setPlaceholderText(QStringLiteral("Search generators, 3D, post-FX…"));
    m_search->setClearButtonEnabled(true);
    bl->addWidget(m_search);
    root->addWidget(bar);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto *inner = new QWidget(scroll);
    m_listLayout = new QVBoxLayout(inner);
    m_listLayout->setContentsMargins(6, 6, 6, 6);
    m_listLayout->setSpacing(4);
    scroll->setWidget(inner);
    root->addWidget(scroll, 1);

    connect(m_search, &QLineEdit::textChanged, this, &EffectsLibraryPanel::rebuild);
    rebuild(QString());
}

void EffectsLibraryPanel::rebuild(const QString &filter) {
    while (QLayoutItem *it = m_listLayout->takeAt(0)) {
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }

    const QString q = filter.trimmed().toLower();
    QStringList catOrder;
    QHash<QString, QVector<const ShaderCatalog::EffectEntry *>> grouped;
    for (const auto &entry : ShaderCatalog::effects()) {
        if (!q.isEmpty() && !entry.label.toLower().contains(q) && !entry.subtitle.toLower().contains(q)
            && !entry.category.toLower().contains(q)) {
            continue;
        }
        if (!grouped.contains(entry.category)) catOrder.append(entry.category);
        grouped[entry.category].append(&entry);
    }

    for (const QString &catTitle : catOrder) {
        const auto &items = grouped[catTitle];
        auto *sec = new CollapsibleSection(catTitle, true, QString::number(items.size()));
        for (const auto *item : items) {
            auto *btn = new QPushButton(sec);
            btn->setStyleSheet(QStringLiteral(
                "QPushButton { background: #181d28; border: 1px solid #242b3b; border-radius: 5px; "
                "padding: 5px 8px; text-align: left; }"
                "QPushButton:hover { background: #212838; border-color: #00b8d4; }"));
            btn->setCursor(Qt::PointingHandCursor);
            auto *hl = new QHBoxLayout(btn);
            hl->setContentsMargins(2, 1, 2, 1);
            hl->setSpacing(7);

            auto *ico = new QLabel(btn);
            ico->setPixmap(StudioIcons::get(item->icon, QColor(item->color), 15).pixmap(15, 15));
            ico->setAttribute(Qt::WA_TransparentForMouseEvents);
            hl->addWidget(ico);

            auto *col = new QVBoxLayout();
            col->setContentsMargins(0, 0, 0, 0);
            col->setSpacing(0);
            auto *t1 = new QLabel(item->label, btn);
            t1->setStyleSheet(QStringLiteral("font-weight: 600; font-size: 11px; color: #e2e8f0; background: transparent; border: none;"));
            t1->setAttribute(Qt::WA_TransparentForMouseEvents);
            auto *t2 = new QLabel(item->subtitle, btn);
            t2->setStyleSheet(QStringLiteral("font-size: 10px; color: #6e7b93; background: transparent; border: none;"));
            t2->setAttribute(Qt::WA_TransparentForMouseEvents);
            col->addWidget(t1);
            col->addWidget(t2);
            hl->addLayout(col, 1);

            auto *plus = new QLabel(QStringLiteral("+"), btn);
            plus->setStyleSheet(QStringLiteral("color: #00e5ff; font-weight: 700; font-size: 13px; background: transparent; border: none;"));
            plus->setAttribute(Qt::WA_TransparentForMouseEvents);
            hl->addWidget(plus);

            btn->setMinimumHeight(38);
            const QString fxId = item->id;
            connect(btn, &QPushButton::clicked, this, [this, fxId]() {
                if (m_builder) m_builder->addEffectPreset(fxId);
            });
            sec->contentLayout()->addWidget(btn);
        }
        m_listLayout->addWidget(sec);
    }
    m_listLayout->addStretch();
}
