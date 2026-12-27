#include "ContentBrowserPanel.h"
#include "ShaderBuilder.h"
#include "ui/StudioIcons.h"

#include <QDrag>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSplitter>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {
class AssetDragList final : public QListWidget {
public:
    explicit AssetDragList(QWidget *parent = nullptr) : QListWidget(parent) {
        setDragEnabled(true);
        setSelectionMode(QAbstractItemView::SingleSelection);
    }

protected:
    void startDrag(Qt::DropActions supportedActions) override {
        Q_UNUSED(supportedActions);
        QListWidgetItem *item = currentItem();
        if (!item) return;
        const QString relPath = item->data(Qt::UserRole + 1).toString();
        if (relPath.isEmpty()) return;
        auto *mime = new QMimeData();
        mime->setData(QStringLiteral("application/x-sonora-asset"), relPath.toUtf8());
        mime->setText(relPath);
        auto *drag = new QDrag(this);
        drag->setMimeData(mime);
        const QPixmap pm = item->icon().pixmap(48, 48);
        if (!pm.isNull()) drag->setPixmap(pm);
        drag->exec(Qt::CopyAction);
    }
};

QIcon makeThumbnailIcon(const QString &fullPath, const QString &kind) {
    if ((kind == QLatin1String("image") || kind == QLatin1String("mask")) && !fullPath.isEmpty()) {
        QPixmap raw(fullPath);
        if (!raw.isNull()) {
            QPixmap scaled(56, 56);
            scaled.fill(QColor(QStringLiteral("#0f1219")));
            QPainter p(&scaled);
            const QPixmap fit = raw.scaled(52, 52, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            p.drawPixmap((56 - fit.width()) / 2, (56 - fit.height()) / 2, fit);
            p.setPen(QPen(QColor(QStringLiteral("#2b3347")), 1));
            p.drawRect(0, 0, 55, 55);
            return QIcon(scaled);
        }
    }
    if (kind == QLatin1String("model")) return StudioIcons::get(QStringLiteral("cube"), QColor("#00e5ff"), 40);
    if (kind == QLatin1String("shader")) return StudioIcons::get(QStringLiteral("code"), QColor("#8b5cf6"), 40);
    if (kind == QLatin1String("font")) return StudioIcons::get(QStringLiteral("font"), QColor("#f59e0b"), 40);
    if (kind == QLatin1String("mask")) return StudioIcons::get(QStringLiteral("mask"), QColor("#ff2a85"), 40);
    return StudioIcons::get(QStringLiteral("image"), QColor("#22d391"), 40);
}
} // namespace

ContentBrowserPanel::ContentBrowserPanel(ShaderBuilder *builder, QWidget *parent)
    : QWidget(parent),
      m_builder(builder) {
    setObjectName(QStringLiteral("PanelSurface"));
    setAcceptDrops(true);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Top bar
    auto *bar = new QFrame(this);
    bar->setObjectName(QStringLiteral("SubHeader"));
    auto *bl = new QHBoxLayout(bar);
    bl->setContentsMargins(6, 4, 6, 4);
    bl->setSpacing(4);

    auto *btnImport = new QPushButton(StudioIcons::get(QStringLiteral("upload"), QColor("#00e5ff"), 14),
                                      QStringLiteral("Import…"), bar);
    btnImport->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    bl->addWidget(btnImport);

    m_btnPurge = new QPushButton(StudioIcons::get(QStringLiteral("trash"), QColor("#fda4af"), 14),
                                 QStringLiteral("Purge Unused"), bar);
    m_btnPurge->setObjectName(QStringLiteral("DangerButton"));
    m_btnPurge->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    bl->addWidget(m_btnPurge);

    bl->addSpacing(6);
    m_search = new QLineEdit(bar);
    m_search->setPlaceholderText(QStringLiteral("Filter project assets…"));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(140);
    m_search->setMaximumWidth(320);
    bl->addWidget(m_search, 1);

    bl->addStretch();
    m_btnView = new QPushButton(QStringLiteral("Grid"), bar);
    m_btnView->setCheckable(true);
    m_btnView->setChecked(true);
    m_btnView->setFixedWidth(56);
    bl->addWidget(m_btnView);
    root->addWidget(bar);

    // Split: folder tree | asset grid
    auto *split = new QSplitter(Qt::Horizontal, this);
    m_tree = new QTreeWidget(split);
    m_tree->setHeaderHidden(true);
    m_tree->setMaximumWidth(185);
    m_tree->setMinimumWidth(120);
    m_tree->setStyleSheet(QStringLiteral("QTreeWidget { border: none; border-right: 1px solid #202635; padding: 4px; }"));

    auto addFolder = [&](const QString &label, const QString &key, const QString &icon, const QString &col) {
        auto *it = new QTreeWidgetItem(m_tree, { label });
        it->setData(0, Qt::UserRole, key);
        it->setIcon(0, StudioIcons::get(icon, QColor(col), 14));
        return it;
    };
    auto *allIt = addFolder(QStringLiteral("All Project Files"), QStringLiteral("all"), QStringLiteral("folder"), QStringLiteral("#00e5ff"));
    addFolder(QStringLiteral("/Assets (Images)"), QStringLiteral("image"), QStringLiteral("image"), QStringLiteral("#22d391"));
    addFolder(QStringLiteral("/Assets/Masks"), QStringLiteral("mask"), QStringLiteral("mask"), QStringLiteral("#ff2a85"));
    addFolder(QStringLiteral("/Shaders"), QStringLiteral("shader"), QStringLiteral("code"), QStringLiteral("#8b5cf6"));
    addFolder(QStringLiteral("/Models"), QStringLiteral("model"), QStringLiteral("cube"), QStringLiteral("#38bdf8"));
    addFolder(QStringLiteral("/Fonts"), QStringLiteral("font"), QStringLiteral("font"), QStringLiteral("#f59e0b"));
    m_tree->setCurrentItem(allIt);

    m_grid = new AssetDragList(split);
    m_grid->setViewMode(QListView::IconMode);
    m_grid->setIconSize(QSize(56, 56));
    m_grid->setGridSize(QSize(102, 86));
    m_grid->setResizeMode(QListView::Adjust);
    m_grid->setWordWrap(true);
    m_grid->setStyleSheet(QStringLiteral("QListWidget { border: none; padding: 6px; }"));
    m_grid->setContextMenuPolicy(Qt::CustomContextMenu);

    split->setStretchFactor(0, 0);
    split->setStretchFactor(1, 1);
    root->addWidget(split, 1);

    connect(btnImport, &QPushButton::clicked, this, [this]() {
        if (m_builder) m_builder->addAssetDialog();
    });
    connect(m_btnPurge, &QPushButton::clicked, this, [this]() {
        if (!m_builder) return;
        const int n = m_builder->purgeUnusedAssets();
        m_builder->logMessage(QStringLiteral("info"), QStringLiteral("Purged %1 unused asset(s).").arg(n));
    });
    connect(m_search, &QLineEdit::textChanged, this, &ContentBrowserPanel::refresh);
    connect(m_btnView, &QPushButton::toggled, this, [this](bool grid) {
        m_gridMode = grid;
        m_btnView->setText(grid ? QStringLiteral("Grid") : QStringLiteral("List"));
        m_grid->setViewMode(grid ? QListView::IconMode : QListView::ListMode);
        m_grid->setIconSize(grid ? QSize(56, 56) : QSize(22, 22));
        m_grid->setGridSize(grid ? QSize(102, 86) : QSize());
    });
    connect(m_tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *cur) {
        if (!cur) return;
        m_activeFolder = cur->data(0, Qt::UserRole).toString();
        refresh();
    });
    connect(m_grid, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (!m_builder || !item) return;
        const QString id = item->data(Qt::UserRole).toString();
        if (id == QLatin1String("__main_shader__")) {
            m_builder->selectLayer(m_builder->selectedLayerId());
        } else {
            m_builder->selectAsset(id);
        }
    });
    connect(m_grid, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        if (!item) return;
        if (item->data(Qt::UserRole + 2).toString() == QLatin1String("shader")) {
            emit openShaderRequested();
        }
    });
    connect(m_grid, &QListWidget::customContextMenuRequested, this, [this](const QPoint &pt) {
        QListWidgetItem *it = m_grid->itemAt(pt);
        if (!it) return;
        m_grid->setCurrentItem(it);
        QMenu menu(this);
        const QString kind = it->data(Qt::UserRole + 2).toString();
        if (kind == QLatin1String("shader")) {
            menu.addAction(QStringLiteral("Open in Shader Editor"), this, &ContentBrowserPanel::openShaderRequested);
        } else {
            menu.addAction(QStringLiteral("Rename…"), this, &ContentBrowserPanel::renameSelected);
            menu.addAction(QStringLiteral("Copy Snippet"), this, [this, it]() {
                if (m_builder) m_builder->copyAssetSnippet(it->data(Qt::UserRole).toString());
            });
            menu.addSeparator();
            menu.addAction(QStringLiteral("Delete Asset"), this, &ContentBrowserPanel::deleteSelected);
        }
        menu.exec(m_grid->mapToGlobal(pt));
    });

    if (m_builder) {
        connect(m_builder, &ShaderBuilder::assetsChanged, this, &ContentBrowserPanel::refresh);
        connect(m_builder, &ShaderBuilder::metaChanged, this, &ContentBrowserPanel::refresh);
        refresh();
    }
}

void ContentBrowserPanel::refresh() {
    if (!m_builder) return;
    m_grid->clear();
    const QString q = m_search->text().trimmed().toLower();
    const QString selAsset = m_builder->selectedAssetId();

    const int unused = m_builder->unusedAssetCount();
    m_btnPurge->setText(unused > 0 ? QStringLiteral("Purge Unused (%1)").arg(unused) : QStringLiteral("Purge Unused"));
    m_btnPurge->setEnabled(unused > 0);

    // Virtual entry for active shader file
    if (m_activeFolder == QLatin1String("all") || m_activeFolder == QLatin1String("shader")) {
        const QString shaderName = QStringLiteral("main.frag");
        if (q.isEmpty() || shaderName.contains(q)) {
            auto *sh = new QListWidgetItem(makeThumbnailIcon(QString(), QStringLiteral("shader")), shaderName, m_grid);
            sh->setData(Qt::UserRole, QStringLiteral("__main_shader__"));
            sh->setData(Qt::UserRole + 1, QStringLiteral("shaders/main.frag"));
            sh->setData(Qt::UserRole + 2, QStringLiteral("shader"));
            sh->setToolTip(QStringLiteral("Active GLSL shader — double-click to edit"));
        }
    }

    for (const auto &a : m_builder->assetDefs()) {
        if (m_activeFolder != QLatin1String("all") && a.kind != m_activeFolder) continue;
        if (!q.isEmpty() && !a.name.toLower().contains(q) && !a.file.toLower().contains(q)) continue;

        const QString full = m_builder->resolveAssetPath(a.file);
        const QString caption = a.refCount > 0 ? QStringLiteral("%1 (%2)").arg(a.name).arg(a.refCount) : a.name;
        auto *it = new QListWidgetItem(makeThumbnailIcon(full, a.kind), caption, m_grid);
        it->setData(Qt::UserRole, a.id);
        it->setData(Qt::UserRole + 1, a.file);
        it->setData(Qt::UserRole + 2, a.kind);
        it->setToolTip(QStringLiteral("%1\n%2 · %3 KB · refs: %4\nDrag onto Viewport or Inspector")
                           .arg(a.file, a.kind)
                           .arg(a.size / 1024.0, 0, 'f', 1)
                           .arg(a.refCount));
        if (a.id == selAsset) m_grid->setCurrentItem(it);
    }
}

void ContentBrowserPanel::renameSelected() {
    if (!m_builder || !m_grid->currentItem()) return;
    const QString id = m_grid->currentItem()->data(Qt::UserRole).toString();
    if (id == QLatin1String("__main_shader__")) return;
    bool ok = false;
    const QString next = QInputDialog::getText(this, QStringLiteral("Rename Asset"),
                                               QStringLiteral("Display name:"), QLineEdit::Normal,
                                               m_grid->currentItem()->text(), &ok);
    if (ok && !next.trimmed().isEmpty()) {
        m_builder->renameAsset(id, next.trimmed());
    }
}

void ContentBrowserPanel::deleteSelected() {
    if (!m_builder || !m_grid->currentItem()) return;
    const QString id = m_grid->currentItem()->data(Qt::UserRole).toString();
    if (id == QLatin1String("__main_shader__")) return;
    if (QMessageBox::question(this, QStringLiteral("Delete Asset"),
                              QStringLiteral("Remove this asset from the project?")) == QMessageBox::Yes) {
        m_builder->removeAsset(id);
    }
}

void ContentBrowserPanel::dragEnterEvent(QDragEnterEvent *e) {
    if (e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void ContentBrowserPanel::dropEvent(QDropEvent *e) {
    if (!m_builder || !e->mimeData()->hasUrls()) return;
    QVariantList urls;
    for (const QUrl &u : e->mimeData()->urls()) urls.append(u);
    const int added = m_builder->addAssetFromUrls(urls);
    m_builder->logMessage(QStringLiteral("info"), QStringLiteral("Imported %1 asset(s) via drag & drop.").arg(added));
    e->acceptProposedAction();
}
