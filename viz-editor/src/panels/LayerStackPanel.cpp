#include "LayerStackPanel.h"
#include "ShaderBuilder.h"
#include "ui/StudioIcons.h"

#include <QAbstractItemView>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QTabWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

LayerStackPanel::LayerStackPanel(ShaderBuilder *builder, QWidget *parent)
    : QWidget(parent),
      m_builder(builder) {
    setObjectName(QStringLiteral("PanelSurface"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Sub-toolbar
    auto *bar = new QFrame(this);
    bar->setObjectName(QStringLiteral("SubHeader"));
    auto *bl = new QHBoxLayout(bar);
    bl->setContentsMargins(6, 4, 6, 4);
    bl->setSpacing(3);

    auto *title = new QLabel(QStringLiteral("SCENE STACK"), bar);
    title->setObjectName(QStringLiteral("SectionTitle"));
    bl->addWidget(title);
    bl->addStretch();

    auto makeIconBtn = [&](const QString &icon, const QString &tip) {
        auto *b = new QPushButton(StudioIcons::get(icon, QColor("#cbd5e1"), 14), QString(), bar);
        b->setObjectName(QStringLiteral("FlatIconButton"));
        b->setFixedSize(24, 22);
        b->setToolTip(tip);
        return b;
    };
    auto *btnAdd = makeIconBtn(QStringLiteral("plus"), QStringLiteral("Add Layer"));
    auto *btnDup = makeIconBtn(QStringLiteral("dup"), QStringLiteral("Duplicate Selected Layer"));
    auto *btnUp = makeIconBtn(QStringLiteral("up"), QStringLiteral("Move Layer Up"));
    auto *btnDown = makeIconBtn(QStringLiteral("down"), QStringLiteral("Move Layer Down"));
    auto *btnDel = makeIconBtn(QStringLiteral("trash"), QStringLiteral("Delete Selected Layer"));

    bl->addWidget(btnAdd);
    bl->addWidget(btnDup);
    bl->addWidget(btnUp);
    bl->addWidget(btnDown);
    bl->addWidget(btnDel);
    root->addWidget(bar);

    m_tabs = new QTabWidget(this);
    m_list = new QListWidget(m_tabs);
    m_list->setDragDropMode(QAbstractItemView::InternalMove);
    m_list->setDefaultDropAction(Qt::MoveAction);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setSpacing(2);
    m_list->setStyleSheet(QStringLiteral("QListWidget { border: none; padding: 4px; }"));
    m_tabs->addTab(m_list, QStringLiteral("Layers"));

    m_hierarchy = new QTreeWidget(m_tabs);
    m_hierarchy->setHeaderHidden(true);
    m_hierarchy->setStyleSheet(QStringLiteral("QTreeWidget { border: none; padding: 4px; }"));
    m_tabs->addTab(m_hierarchy, QStringLiteral("Hierarchy"));
    root->addWidget(m_tabs, 1);

    connect(btnAdd, &QPushButton::clicked, this, &LayerStackPanel::addLayerMenu);
    connect(btnDup, &QPushButton::clicked, this, &LayerStackPanel::duplicateSelected);
    connect(btnUp, &QPushButton::clicked, this, [this]() { moveSelected(-1); });
    connect(btnDown, &QPushButton::clicked, this, [this]() { moveSelected(1); });
    connect(btnDel, &QPushButton::clicked, this, &LayerStackPanel::removeSelected);

    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_rebuilding || !m_builder || row < 0) return;
        const QString id = m_list->item(row)->data(Qt::UserRole).toString();
        if (!id.isEmpty()) m_builder->selectLayer(id);
    });

    connect(m_list->model(), &QAbstractItemModel::rowsMoved, this,
            [this](const QModelIndex &, int start, int, const QModelIndex &, int dest) {
                if (m_rebuilding || !m_builder) return;
                int target = dest > start ? dest - 1 : dest;
                if (start != target) m_builder->reorderLayer(start, target);
            });

    connect(m_hierarchy, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *cur) {
        if (m_rebuilding || !m_builder || !cur) return;
        const QString id = cur->data(0, Qt::UserRole).toString();
        if (!id.isEmpty()) m_builder->selectLayer(id);
    });

    if (m_builder) {
        connect(m_builder, &ShaderBuilder::layersChanged, this, &LayerStackPanel::refresh);
        connect(m_builder, &ShaderBuilder::selectionChanged, this, &LayerStackPanel::refresh);
        refresh();
    }
}

void LayerStackPanel::refresh() {
    if (!m_builder) return;
    m_rebuilding = true;
    m_list->clear();
    m_hierarchy->clear();

    auto *sceneRoot = new QTreeWidgetItem(m_hierarchy, { QStringLiteral("Scene Root — %1").arg(m_builder->presetName()) });
    sceneRoot->setIcon(0, StudioIcons::get(QStringLiteral("sparkle"), QColor("#00e5ff"), 14));
    sceneRoot->setExpanded(true);

    const auto &layers = m_builder->layerDefs();
    const QString selId = m_builder->selectedLayerId();
    int selRow = -1;

    for (int i = 0; i < layers.size(); ++i) {
        const auto &l = layers[i];
        auto *item = new QListWidgetItem(m_list);
        item->setData(Qt::UserRole, l.id);
        item->setSizeHint(QSize(0, 44));

        auto *row = new QWidget(m_list);
        auto *rl = new QHBoxLayout(row);
        rl->setContentsMargins(6, 4, 6, 4);
        rl->setSpacing(6);

        // Visibility eye toggle
        auto *eyeBtn = new QPushButton(StudioIcons::get(l.visible ? QStringLiteral("eye") : QStringLiteral("eye-off"),
                                                        l.visible ? QColor("#00e5ff") : QColor("#556075"), 14),
                                       QString(), row);
        eyeBtn->setObjectName(QStringLiteral("FlatIconButton"));
        eyeBtn->setFixedSize(22, 22);
        eyeBtn->setToolTip(QStringLiteral("Toggle Layer Visibility"));
        const QString layerId = l.id;
        const bool nextVis = !l.visible;
        connect(eyeBtn, &QPushButton::clicked, this, [this, layerId, nextVis]() {
            m_builder->setLayerProp(layerId, QStringLiteral("visible"), nextVis);
        });
        rl->addWidget(eyeBtn);

        // Type glyph
        QString iconName = QStringLiteral("sparkle");
        QColor iconCol(QStringLiteral("#8b5cf6"));
        if (l.type == QLatin1String("model3d")) { iconName = QStringLiteral("cube"); iconCol = QColor(QStringLiteral("#00e5ff")); }
        else if (l.type == QLatin1String("image")) { iconName = QStringLiteral("image"); iconCol = QColor(QStringLiteral("#22d391")); }
        else if (l.type == QLatin1String("hud")) { iconName = QStringLiteral("clock"); iconCol = QColor(QStringLiteral("#f59e0b")); }
        else if (l.type == QLatin1String("postfx")) { iconName = QStringLiteral("bolt"); iconCol = QColor(QStringLiteral("#ff2a85")); }

        auto *kindLbl = new QLabel(row);
        kindLbl->setPixmap(StudioIcons::get(iconName, iconCol, 15).pixmap(15, 15));
        rl->addWidget(kindLbl);

        auto *txtCol = new QVBoxLayout();
        txtCol->setContentsMargins(0, 0, 0, 0);
        txtCol->setSpacing(1);
        auto *nameLbl = new QLabel(l.name, row);
        nameLbl->setStyleSheet(QStringLiteral("font-weight: 600; color: %1; font-size: 12px;")
                                   .arg(l.visible ? QStringLiteral("#e6eaf2") : QStringLiteral("#647087")));
        auto *subLbl = new QLabel(QStringLiteral("%1 · %2%").arg(l.blendMode.toUpper()).arg(qRound(l.opacity * 100.0)), row);
        subLbl->setStyleSheet(QStringLiteral("color: #6b7790; font-size: 10px;"));
        txtCol->addWidget(nameLbl);
        txtCol->addWidget(subLbl);
        rl->addLayout(txtCol, 1);

        if (l.mask.type != QLatin1String("none")) {
            auto *maskBadge = new QLabel(QStringLiteral("M"), row);
            maskBadge->setToolTip(QStringLiteral("Mask: %1").arg(l.mask.type));
            maskBadge->setStyleSheet(QStringLiteral(
                "background: rgba(255,42,133,40); color: #ff6aa8; border: 1px solid rgba(255,42,133,110); "
                "border-radius: 3px; font-size: 9px; font-weight: 700; padding: 0px 4px;"));
            rl->addWidget(maskBadge);
        }

        if (l.type == QLatin1String("shader")) {
            auto *codeBtn = new QPushButton(StudioIcons::get(QStringLiteral("code"), QColor("#9aa5ba"), 12), QString(), row);
            codeBtn->setObjectName(QStringLiteral("FlatIconButton"));
            codeBtn->setFixedSize(20, 20);
            codeBtn->setToolTip(QStringLiteral("Edit Shader GLSL"));
            connect(codeBtn, &QPushButton::clicked, this, [this, layerId]() {
                m_builder->selectLayer(layerId);
                emit editShaderRequested();
            });
            rl->addWidget(codeBtn);
        }

        m_list->setItemWidget(item, row);
        if (l.id == selId) selRow = i;

        auto *hItem = new QTreeWidgetItem(sceneRoot, { QStringLiteral("%1  [%2]").arg(l.name, l.type) });
        hItem->setData(0, Qt::UserRole, l.id);
        hItem->setIcon(0, StudioIcons::get(iconName, iconCol, 13));
        if (l.id == selId) m_hierarchy->setCurrentItem(hItem);
    }

    if (selRow >= 0) m_list->setCurrentRow(selRow);
    m_rebuilding = false;
}

void LayerStackPanel::addLayerMenu() {
    if (!m_builder) return;
    QMenu menu(this);
    menu.addAction(StudioIcons::get(QStringLiteral("sparkle"), QColor("#8b5cf6"), 14),
                   QStringLiteral("Shader Layer"), this, [this]() {
                       m_builder->addLayer(QStringLiteral("shader"), QStringLiteral("Custom Shader Layer"));
                   });
    menu.addAction(StudioIcons::get(QStringLiteral("cube"), QColor("#00e5ff"), 14),
                   QStringLiteral("3D Model Layer"), this, [this]() {
                       m_builder->addLayer(QStringLiteral("model3d"), QStringLiteral("3D Model Overlay"));
                   });
    menu.addAction(StudioIcons::get(QStringLiteral("image"), QColor("#22d391"), 14),
                   QStringLiteral("Image / Cutout Layer"), this, [this]() {
                       m_builder->addLayer(QStringLiteral("image"), QStringLiteral("Image Cutout Layer"));
                   });
    menu.addAction(StudioIcons::get(QStringLiteral("bolt"), QColor("#ff2a85"), 14),
                   QStringLiteral("Post-FX Layer"), this, [this]() {
                       m_builder->addLayer(QStringLiteral("postfx"), QStringLiteral("Post-FX Adjustment"));
                   });
    menu.addAction(StudioIcons::get(QStringLiteral("clock"), QColor("#f59e0b"), 14),
                   QStringLiteral("HUD Text / Clock"), this, [this]() {
                       m_builder->addLayer(QStringLiteral("hud"), QStringLiteral("Track Title HUD"));
                   });
    menu.exec(QCursor::pos());
}

void LayerStackPanel::removeSelected() {
    if (!m_builder) return;
    m_builder->removeLayer(m_builder->selectedLayerId());
}

void LayerStackPanel::moveSelected(int delta) {
    if (!m_builder) return;
    const int row = m_list->currentRow();
    const int next = row + delta;
    if (row >= 0 && next >= 0 && next < m_list->count()) {
        m_builder->reorderLayer(row, next);
    }
}

void LayerStackPanel::duplicateSelected() {
    if (!m_builder) return;
    const QString selId = m_builder->selectedLayerId();
    for (const auto &l : m_builder->layerDefs()) {
        if (l.id == selId) {
            m_builder->addLayer(l.type, l.name + QStringLiteral(" Copy"), l.assetRef);
            return;
        }
    }
}
