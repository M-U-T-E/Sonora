#include "InspectorPanel.h"
#include "MaskPainter.h"
#include "ShaderBuilder.h"
#include "ui/StudioIcons.h"
#include "widgets/CollapsibleSection.h"
#include "widgets/ColorSwatchButton.h"
#include "widgets/ScrubSpinSlider.h"
#include "widgets/XYPadWidget.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFont>
#include <QHBoxLayout>
#include <QImageReader>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>

namespace {

class ResettableLabel final : public QLabel {
public:
    explicit ResettableLabel(const QString &text, std::function<void()> onReset, QWidget *parent = nullptr)
        : QLabel(text, parent), m_onReset(std::move(onReset)) {
        setToolTip(QStringLiteral("Double-click to reset to default"));
    }

protected:
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton && m_onReset) {
            m_onReset();
            e->accept();
            return;
        }
        QLabel::mouseDoubleClickEvent(e);
    }

private:
    std::function<void()> m_onReset;
};

class FileDropSlot final : public QFrame {
public:
    FileDropSlot(const QString &filePath, std::function<void(const QString &)> onDropAsset, QWidget *parent = nullptr)
        : QFrame(parent), m_onDrop(std::move(onDropAsset)) {
        setAcceptDrops(true);
        setStyleSheet(QStringLiteral(
            "QFrame { background: #0f1219; border: 1px dashed #323b50; border-radius: 4px; padding: 2px 6px; }"));
        auto *hl = new QHBoxLayout(this);
        hl->setContentsMargins(4, 2, 4, 2);
        auto *lbl = new QLabel(filePath.isEmpty() ? QStringLiteral("Drop asset here or Browse…") : filePath, this);
        lbl->setStyleSheet(QStringLiteral("border: none; font-size: 10px; color: %1;")
                               .arg(filePath.isEmpty() ? QStringLiteral("#647087") : QStringLiteral("#22d391")));
        hl->addWidget(lbl, 1);
    }

protected:
    void dragEnterEvent(QDragEnterEvent *e) override {
        if (e->mimeData()->hasFormat(QStringLiteral("application/x-sonora-asset"))) e->acceptProposedAction();
    }
    void dropEvent(QDropEvent *e) override {
        if (e->mimeData()->hasFormat(QStringLiteral("application/x-sonora-asset")) && m_onDrop) {
            m_onDrop(QString::fromUtf8(e->mimeData()->data(QStringLiteral("application/x-sonora-asset"))));
            e->acceptProposedAction();
        }
    }

private:
    std::function<void(const QString &)> m_onDrop;
};

QWidget *makeRow(const QString &labelText, QWidget *control, std::function<void()> onReset = nullptr) {
    auto *w = new QWidget();
    auto *hl = new QHBoxLayout(w);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(6);
    QLabel *lbl = onReset ? static_cast<QLabel *>(new ResettableLabel(labelText, std::move(onReset), w))
                          : new QLabel(labelText, w);
    lbl->setStyleSheet(QStringLiteral("color: #9aa5ba; font-size: 11px;"));
    lbl->setMinimumWidth(86);
    lbl->setMaximumWidth(116);
    hl->addWidget(lbl);
    hl->addWidget(control, 1);
    return w;
}

QColor modColorFor(const QString &mod) {
    if (mod == QLatin1String("bass")) return QColor(QStringLiteral("#ff2a85"));
    if (mod == QLatin1String("mid")) return QColor(QStringLiteral("#00e5ff"));
    if (mod == QLatin1String("high")) return QColor(QStringLiteral("#22d391"));
    if (mod == QLatin1String("lfo")) return QColor(QStringLiteral("#8b5cf6"));
    return QColor(QStringLiteral("#566278"));
}

} // namespace

InspectorPanel::InspectorPanel(ShaderBuilder *builder, MaskPainter *mask, QWidget *parent)
    : QWidget(parent),
      m_builder(builder),
      m_mask(mask) {
    setObjectName(QStringLiteral("PanelSurface"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_inner = new QWidget(m_scroll);
    m_layout = new QVBoxLayout(m_inner);
    m_layout->setContentsMargins(8, 8, 8, 12);
    m_layout->setSpacing(7);
    m_scroll->setWidget(m_inner);
    root->addWidget(m_scroll, 1);

    auto scheduleRefresh = [this]() {
        if (m_refreshQueued) return;
        m_refreshQueued = true;
        QTimer::singleShot(0, this, [this]() {
            m_refreshQueued = false;
            refresh();
        });
    };

    if (m_builder) {
        connect(m_builder, &ShaderBuilder::selectionChanged, this, scheduleRefresh);
        connect(m_builder, &ShaderBuilder::layersChanged, this, scheduleRefresh);
        connect(m_builder, &ShaderBuilder::paramsChanged, this, scheduleRefresh);
        connect(m_builder, &ShaderBuilder::assetsChanged, this, scheduleRefresh);
        connect(m_builder, &ShaderBuilder::recipeChanged, this, scheduleRefresh);
        connect(m_builder, &ShaderBuilder::modConfigChanged, this, scheduleRefresh);
        connect(m_builder, &ShaderBuilder::modelConfigChanged, this, scheduleRefresh);
    }
    if (m_mask) {
        connect(m_mask, &MaskPainter::maskChanged, this, scheduleRefresh);
        connect(m_mask, &MaskPainter::toolChanged, this, scheduleRefresh);
    }
    refresh();
}

void InspectorPanel::clearContent() {
    auto clearLayout = [](auto &&self, QLayout *lay) -> void {
        while (QLayoutItem *it = lay->takeAt(0)) {
            if (QWidget *w = it->widget()) w->deleteLater();
            if (QLayout *sub = it->layout()) {
                self(self, sub);
                delete sub;
            }
            delete it;
        }
    };
    clearLayout(clearLayout, m_layout);
}

void InspectorPanel::refresh() {
    if (!m_builder) return;
    clearContent();
    if (!m_builder->selectedAssetId().isEmpty()) {
        buildAssetInspector();
    } else {
        buildLayerInspector();
    }
    m_layout->addStretch();
}

void InspectorPanel::buildAssetInspector() {
    const QVariantMap asset = m_builder->selectedAsset();
    const QString id = asset.value(QStringLiteral("id")).toString();
    const QString name = asset.value(QStringLiteral("name")).toString();
    const QString file = asset.value(QStringLiteral("file")).toString();
    const QString kind = asset.value(QStringLiteral("kind")).toString();
    const qint64 size = asset.value(QStringLiteral("size")).toLongLong();
    const int refCount = asset.value(QStringLiteral("refCount")).toInt();
    const QString fullPath = m_builder->resolveAssetPath(file);

    auto *head = new QFrame(m_inner);
    head->setObjectName(QStringLiteral("CardBox"));
    auto *hl = new QVBoxLayout(head);
    hl->setContentsMargins(10, 10, 10, 10);
    hl->setSpacing(6);

    auto *top = new QHBoxLayout();
    auto *tLbl = new QLabel(name, head);
    tLbl->setStyleSheet(QStringLiteral("font-weight: 700; font-size: 13px; color: #e6eaf2;"));
    top->addWidget(tLbl, 1);
    auto *badge = new QLabel(kind.toUpper(), head);
    badge->setObjectName(QStringLiteral("BadgeViolet"));
    top->addWidget(badge);
    hl->addLayout(top);

    auto *sub = new QLabel(QStringLiteral("%1 · %2 KB · refs: %3").arg(file).arg(size / 1024.0, 0, 'f', 1).arg(refCount), head);
    sub->setStyleSheet(QStringLiteral("color: #7c879f; font-size: 10px;"));
    sub->setWordWrap(true);
    hl->addWidget(sub);

    if ((kind == QLatin1String("image") || kind == QLatin1String("mask")) && !fullPath.isEmpty()) {
        QPixmap pm(fullPath);
        if (!pm.isNull()) {
            auto *pv = new QLabel(head);
            pv->setAlignment(Qt::AlignCenter);
            pv->setStyleSheet(QStringLiteral("background: #0b0d12; border: 1px solid #222838; border-radius: 4px; padding: 4px;"));
            pv->setPixmap(pm.scaled(260, 140, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            hl->addWidget(pv);
        }
        const QSize dims = QImageReader(fullPath).size();
        if (dims.isValid()) {
            hl->addWidget(new QLabel(QStringLiteral("Resolution: %1 × %2 px").arg(dims.width()).arg(dims.height()), head));
        }
    }
    m_layout->addWidget(head);

    if (kind == QLatin1String("image") || kind == QLatin1String("mask")) {
        auto *texSec = new CollapsibleSection(QStringLiteral("Texture Sampler"), true);
        auto *slotCombo = new QComboBox();
        slotCombo->addItem(QStringLiteral("Unbound"), -1);
        slotCombo->addItem(QStringLiteral("uTex0 (Slot 0)"), 0);
        slotCombo->addItem(QStringLiteral("uTex1 (Slot 1)"), 1);
        slotCombo->setCurrentIndex(slotCombo->findData(asset.value(QStringLiteral("slot"), -1).toInt()));
        connect(slotCombo, &QComboBox::currentIndexChanged, this, [this, id, slotCombo]() {
            m_builder->setAssetSlot(id, slotCombo->currentData().toInt());
        });
        texSec->contentLayout()->addWidget(makeRow(QStringLiteral("Shader Slot"), slotCombo));

        auto *wrapCombo = new QComboBox();
        wrapCombo->addItems({ QStringLiteral("clamp"), QStringLiteral("repeat") });
        wrapCombo->setCurrentText(asset.value(QStringLiteral("wrapMode"), QStringLiteral("clamp")).toString());
        connect(wrapCombo, &QComboBox::currentTextChanged, this, [this, id](const QString &v) {
            m_builder->setAssetMeta(id, QStringLiteral("wrapMode"), v);
        });
        texSec->contentLayout()->addWidget(makeRow(QStringLiteral("Wrap Mode"), wrapCombo));

        auto *filtCombo = new QComboBox();
        filtCombo->addItems({ QStringLiteral("linear"), QStringLiteral("nearest") });
        filtCombo->setCurrentText(asset.value(QStringLiteral("filterMode"), QStringLiteral("linear")).toString());
        connect(filtCombo, &QComboBox::currentTextChanged, this, [this, id](const QString &v) {
            m_builder->setAssetMeta(id, QStringLiteral("filterMode"), v);
        });
        texSec->contentLayout()->addWidget(makeRow(QStringLiteral("Filter Mode"), filtCombo));

        auto *mipChk = new QCheckBox(QStringLiteral("Generate Mipmaps"));
        mipChk->setChecked(asset.value(QStringLiteral("mipmaps")).toBool());
        connect(mipChk, &QCheckBox::toggled, this, [this, id](bool on) {
            m_builder->setAssetMeta(id, QStringLiteral("mipmaps"), on);
        });
        texSec->contentLayout()->addWidget(mipChk);

        if (kind == QLatin1String("mask") && m_mask) {
            auto *btnUseMask = new QPushButton(QStringLiteral("Apply as Active Layer Mask"));
            connect(btnUseMask, &QPushButton::clicked, this, [this, fullPath]() {
                if (m_mask->loadMaskImage(fullPath)) {
                    m_builder->setLayerProp(m_builder->selectedLayerId(), QStringLiteral("maskType"), QStringLiteral("image"));
                }
            });
            texSec->contentLayout()->addWidget(btnUseMask);
        }
        m_layout->addWidget(texSec);
    }

    auto *actRow = new QHBoxLayout();
    auto *btnBack = new QPushButton(QStringLiteral("← Back to Layer"));
    connect(btnBack, &QPushButton::clicked, this, [this]() { m_builder->selectLayer(m_builder->selectedLayerId()); });
    auto *btnRename = new QPushButton(QStringLiteral("Rename…"));
    connect(btnRename, &QPushButton::clicked, this, [this, id, name]() {
        bool ok = false;
        const QString next = QInputDialog::getText(this, QStringLiteral("Rename Asset"), QStringLiteral("Name:"), QLineEdit::Normal, name, &ok);
        if (ok && !next.trimmed().isEmpty()) m_builder->renameAsset(id, next.trimmed());
    });
    auto *btnSnip = new QPushButton(QStringLiteral("Copy Snippet"));
    connect(btnSnip, &QPushButton::clicked, this, [this, id]() { m_builder->copyAssetSnippet(id); });
    actRow->addWidget(btnBack);
    actRow->addWidget(btnRename);
    actRow->addWidget(btnSnip);
    m_layout->addLayout(actRow);

    auto *btnDel = new QPushButton(QStringLiteral("Delete Asset from Project"));
    btnDel->setObjectName(QStringLiteral("DangerButton"));
    connect(btnDel, &QPushButton::clicked, this, [this, id]() { m_builder->removeAsset(id); });
    m_layout->addWidget(btnDel);
}

void InspectorPanel::buildLayerInspector() {
    ProjectModel::Layer activeLayer;
    bool foundLayer = false;
    for (const auto &l : m_builder->layerDefs()) {
        if (l.id == m_builder->selectedLayerId()) {
            activeLayer = l;
            foundLayer = true;
            break;
        }
    }

    // Header Card
    auto *head = new QFrame(m_inner);
    head->setObjectName(QStringLiteral("CardBox"));
    auto *hl = new QVBoxLayout(head);
    hl->setContentsMargins(10, 8, 10, 8);
    hl->setSpacing(6);

    auto *top = new QHBoxLayout();
    auto *nameLbl = new QLabel(foundLayer ? activeLayer.name : m_builder->presetName(), head);
    nameLbl->setStyleSheet(QStringLiteral("font-weight: 700; font-size: 13px; color: #e6eaf2;"));
    top->addWidget(nameLbl, 1);
    auto *typeBadge = new QLabel(foundLayer ? activeLayer.type.toUpper() : QStringLiteral("SCENE"), head);
    typeBadge->setObjectName(QStringLiteral("BadgeCyan"));
    top->addWidget(typeBadge);
    hl->addLayout(top);

    auto *btnEditShader = new QPushButton(StudioIcons::get(QStringLiteral("code"), Qt::white, 14),
                                          QStringLiteral("Edit Shader  </>"), head);
    btnEditShader->setObjectName(QStringLiteral("AccentVioletButton"));
    connect(btnEditShader, &QPushButton::clicked, this, &InspectorPanel::editShaderRequested);
    hl->addWidget(btnEditShader);
    m_layout->addWidget(head);

    // Layer Properties
    if (foundLayer) {
        auto *lSec = new CollapsibleSection(QStringLiteral("Layer"), true);
        auto *visChk = new QCheckBox(QStringLiteral("Visible"));
        visChk->setChecked(activeLayer.visible);
        const QString lid = activeLayer.id;
        connect(visChk, &QCheckBox::toggled, this, [this, lid](bool on) {
            m_builder->setLayerProp(lid, QStringLiteral("visible"), on);
        });
        lSec->contentLayout()->addWidget(visChk);

        auto *blendCombo = new QComboBox();
        blendCombo->addItems({ QStringLiteral("normal"), QStringLiteral("additive"), QStringLiteral("screen"),
                               QStringLiteral("multiply"), QStringLiteral("difference") });
        blendCombo->setCurrentText(activeLayer.blendMode);
        connect(blendCombo, &QComboBox::currentTextChanged, this, [this, lid](const QString &b) {
            m_builder->setLayerProp(lid, QStringLiteral("blendMode"), b);
        });
        lSec->contentLayout()->addWidget(makeRow(QStringLiteral("Blend Mode"), blendCombo));

        auto *opSl = new ScrubSpinSlider(0.0, 1.0, activeLayer.opacity, 1.0, 0.01);
        connect(opSl, &ScrubSpinSlider::gestureStarted, this, [this]() { m_builder->beginEditGesture(QStringLiteral("Layer Opacity")); });
        connect(opSl, &ScrubSpinSlider::valueChanged, this, [this, lid](double v) {
            m_builder->setLayerProp(lid, QStringLiteral("opacity"), v);
        });
        connect(opSl, &ScrubSpinSlider::gestureEnded, this, [this]() { m_builder->endEditGesture(); });
        lSec->contentLayout()->addWidget(makeRow(QStringLiteral("Opacity"), opSl));
        m_layout->addWidget(lSec);
    }

    // Scene & Preset Metadata
    auto *scSec = new CollapsibleSection(QStringLiteral("Scene & Metadata"), false);
    auto *nameEdit = new QLineEdit(m_builder->presetName());
    connect(nameEdit, &QLineEdit::editingFinished, this, [this, nameEdit]() { m_builder->setPresetName(nameEdit->text()); });
    scSec->contentLayout()->addWidget(makeRow(QStringLiteral("Name"), nameEdit));

    auto *authEdit = new QLineEdit(m_builder->presetAuthor());
    connect(authEdit, &QLineEdit::editingFinished, this, [this, authEdit]() { m_builder->setPresetAuthor(authEdit->text()); });
    scSec->contentLayout()->addWidget(makeRow(QStringLiteral("Author"), authEdit));

    auto *sceneCombo = new QComboBox();
    sceneCombo->addItems({ QStringLiteral("Neon Singularity"), QStringLiteral("Hyper Tunnel"),
                           QStringLiteral("Liquid Orb"), QStringLiteral("Cyber Terrain"),
                           QStringLiteral("Laser Matrix"), QStringLiteral("Prism Rings") });
    sceneCombo->setCurrentIndex(std::clamp(m_builder->baseScene(), 0, 5));
    connect(sceneCombo, &QComboBox::currentIndexChanged, this, [this](int idx) { m_builder->setBaseScene(idx); });
    scSec->contentLayout()->addWidget(makeRow(QStringLiteral("Base Scene"), sceneCombo));
    m_layout->addWidget(scSec);

    // Modulation Matrix
    auto *modSec = new CollapsibleSection(QStringLiteral("Modulation Matrix"), true);
    auto *lfoRate = new ScrubSpinSlider(0.05, 8.0, m_builder->lfoRate(), 1.2, 0.05);
    lfoRate->setAccentColor(QColor(QStringLiteral("#8b5cf6")));
    connect(lfoRate, &ScrubSpinSlider::gestureStarted, this, [this]() { m_builder->beginEditGesture(QStringLiteral("LFO Rate")); });
    connect(lfoRate, &ScrubSpinSlider::valueChanged, this, [this](double v) { m_builder->setLfoRate(v); });
    connect(lfoRate, &ScrubSpinSlider::gestureEnded, this, [this]() { m_builder->endEditGesture(); });
    modSec->contentLayout()->addWidget(makeRow(QStringLiteral("LFO Rate"), lfoRate));

    auto *lfoShape = new QComboBox();
    lfoShape->addItems({ QStringLiteral("sine"), QStringLiteral("tri"), QStringLiteral("saw"), QStringLiteral("square") });
    lfoShape->setCurrentText(m_builder->lfoShape());
    connect(lfoShape, &QComboBox::currentTextChanged, this, [this](const QString &s) { m_builder->setLfoShape(s); });
    modSec->contentLayout()->addWidget(makeRow(QStringLiteral("LFO Shape"), lfoShape));

    auto *sens = new ScrubSpinSlider(0.0, 3.0, m_builder->audioSens(), 1.0, 0.05);
    sens->setAccentColor(QColor(QStringLiteral("#ff2a85")));
    connect(sens, &ScrubSpinSlider::gestureStarted, this, [this]() { m_builder->beginEditGesture(QStringLiteral("Audio Sens")); });
    connect(sens, &ScrubSpinSlider::valueChanged, this, [this](double v) { m_builder->setAudioSens(v); });
    connect(sens, &ScrubSpinSlider::gestureEnded, this, [this]() { m_builder->endEditGesture(); });
    modSec->contentLayout()->addWidget(makeRow(QStringLiteral("Audio Sens"), sens));

    auto *btnMutate = new QPushButton(StudioIcons::get(QStringLiteral("mutate"), QColor("#00e5ff"), 14),
                                      QStringLiteral("MUTATE Parameters"));
    connect(btnMutate, &QPushButton::clicked, this, [this]() { m_builder->mutate(); });
    modSec->contentLayout()->addWidget(btnMutate);
    m_layout->addWidget(modSec);

    // Parameter actions strip (wrapped in QWidget so clearContent always removes it cleanly)
    auto *pBarWrap = new QWidget(m_inner);
    auto *pBar = new QHBoxLayout(pBarWrap);
    pBar->setContentsMargins(0, 2, 0, 0);
    pBar->setSpacing(4);
    auto *btnAddP = new QPushButton(StudioIcons::get(QStringLiteral("plus"), QColor("#00e5ff"), 12), QStringLiteral("Param"), pBarWrap);
    auto *btnParse = new QPushButton(QStringLiteral("Parse @param"), pBarWrap);
    auto *btnResetAll = new QPushButton(QStringLiteral("Reset"), pBarWrap);
    connect(btnAddP, &QPushButton::clicked, this, &InspectorPanel::addParamRequested);
    connect(btnParse, &QPushButton::clicked, this, [this]() { m_builder->parseAnnotationsFromCode(); });
    connect(btnResetAll, &QPushButton::clicked, this, [this]() { m_builder->resetParams(); });
    pBar->addWidget(btnAddP);
    pBar->addWidget(btnParse);
    pBar->addWidget(btnResetAll);
    m_layout->addWidget(pBarWrap);

    // Grouped Auto-Generated Shader Parameters
    QStringList groupOrder;
    QHash<QString, QVector<ShaderBuilder::ParamDef>> grouped;
    for (const auto &p : m_builder->paramDefs()) {
        const QString g = p.group.isEmpty() ? QStringLiteral("Controls") : p.group;
        if (!grouped.contains(g)) groupOrder.append(g);
        grouped[g].append(p);
    }

    for (const QString &g : groupOrder) {
        const auto &list = grouped[g];
        auto *sec = new CollapsibleSection(g, true, QString::number(list.size()));
        for (const auto &p : list) {
            const QString pid = p.id;
            auto *card = new QFrame(sec);
            card->setStyleSheet(QStringLiteral("QFrame { background: #141822; border: 1px solid #202635; border-radius: 4px; }"));
            auto *cl = new QVBoxLayout(card);
            cl->setContentsMargins(6, 5, 6, 5);
            cl->setSpacing(4);

            // Top row: label (double-click reset) | Exposed star | Audio Bind pill | Delete
            auto *hdr = new QHBoxLayout();
            hdr->setSpacing(3);
            auto *lbl = new ResettableLabel(p.label, [this, pid]() { m_builder->resetParam(pid); }, card);
            lbl->setStyleSheet(QStringLiteral("border: none; color: #dce2ee; font-size: 11px; font-weight: 600;"));
            hdr->addWidget(lbl, 1);

            auto *star = new QPushButton(StudioIcons::get(p.exposed ? QStringLiteral("star") : QStringLiteral("star-outline"),
                                                          p.exposed ? QColor("#fbbf24") : QColor("#566278"), 12),
                                         QString(), card);
            star->setObjectName(QStringLiteral("FlatIconButton"));
            star->setFixedSize(20, 18);
            star->setToolTip(p.exposed ? QStringLiteral("Exposed in Sonora Player Dock (click to hide)")
                                       : QStringLiteral("Hidden from Sonora Player Dock (click to expose)"));
            const bool nextExp = !p.exposed;
            connect(star, &QPushButton::clicked, this, [this, pid, nextExp]() { m_builder->setParamExposed(pid, nextExp); });
            hdr->addWidget(star);

            if (p.type == QLatin1String("float") || p.type == QLatin1String("xy")) {
                auto *modBtn = new QPushButton(p.mod == QLatin1String("none") ? QStringLiteral("BIND") : p.mod.toUpper(), card);
                modBtn->setFixedHeight(18);
                const QColor mc = modColorFor(p.mod);
                modBtn->setStyleSheet(QStringLiteral(
                    "QPushButton { font-size: 9px; font-weight: 700; padding: 0px 5px; border-radius: 3px; "
                    "color: %1; border: 1px solid %1; background: transparent; }").arg(mc.name()));
                modBtn->setToolTip(QStringLiteral("Cycle Audio / LFO binding (none → LFO → Bass → Mid → High)"));
                connect(modBtn, &QPushButton::clicked, this, [this, pid]() { m_builder->cycleParamMod(pid); });
                hdr->addWidget(modBtn);
            }

            auto *del = new QPushButton(QStringLiteral("×"), card);
            del->setObjectName(QStringLiteral("FlatIconButton"));
            del->setFixedSize(18, 18);
            del->setToolTip(QStringLiteral("Remove parameter"));
            connect(del, &QPushButton::clicked, this, [this, pid]() { m_builder->removeParam(pid); });
            hdr->addWidget(del);
            cl->addLayout(hdr);

            // Control widget by type (zero-recompile uniform updates!)
            if (p.type == QLatin1String("float")) {
                auto *sl = new ScrubSpinSlider(p.minVal, p.maxVal, p.value, p.defaultVal, p.step, card);
                if (p.mod != QLatin1String("none")) sl->setAccentColor(modColorFor(p.mod));
                connect(sl, &ScrubSpinSlider::gestureStarted, this, [this, p]() {
                    m_builder->beginEditGesture(QStringLiteral("Edit %1").arg(p.label));
                });
                connect(sl, &ScrubSpinSlider::valueChanged, this, [this, pid](double v) {
                    m_builder->setParamValue(pid, v);
                });
                connect(sl, &ScrubSpinSlider::gestureEnded, this, [this]() { m_builder->endEditGesture(); });
                cl->addWidget(sl);

                if (p.mod != QLatin1String("none")) {
                    auto *msl = new ScrubSpinSlider(0.0, 2.0, p.modAmount, 0.5, 0.02, card);
                    msl->setAccentColor(modColorFor(p.mod));
                    connect(msl, &ScrubSpinSlider::gestureStarted, this, [this, p]() {
                        m_builder->beginEditGesture(QStringLiteral("Mod Depth %1").arg(p.label));
                    });
                    connect(msl, &ScrubSpinSlider::valueChanged, this, [this, pid](double v) {
                        m_builder->setParamModAmount(pid, v);
                    });
                    connect(msl, &ScrubSpinSlider::gestureEnded, this, [this]() { m_builder->endEditGesture(); });
                    cl->addWidget(makeRow(QStringLiteral("Mod Depth"), msl));
                }
            } else if (p.type == QLatin1String("bool")) {
                auto *chk = new QCheckBox(p.value >= 0.5 ? QStringLiteral("Enabled") : QStringLiteral("Disabled"), card);
                chk->setChecked(p.value >= 0.5);
                connect(chk, &QCheckBox::toggled, this, [this, pid](bool on) {
                    m_builder->setParamValue(pid, on ? 1.0 : 0.0);
                });
                cl->addWidget(chk);
            } else if (p.type == QLatin1String("choice")) {
                auto *cmb = new QComboBox(card);
                cmb->addItems(p.options);
                cmb->setCurrentIndex(std::clamp(static_cast<int>(qRound(p.value)), 0, std::max(0, static_cast<int>(p.options.size()) - 1)));
                connect(cmb, &QComboBox::currentIndexChanged, this, [this, pid](int idx) {
                    m_builder->setParamValue(pid, static_cast<double>(idx));
                });
                cl->addWidget(cmb);
            } else if (p.type == QLatin1String("color")) {
                auto *sw = new ColorSwatchButton(QColor(p.color), card);
                connect(sw, &ColorSwatchButton::colorChanged, this, [this, pid](const QColor &c) {
                    m_builder->setColorValue(pid, c.name(QColor::HexRgb).toUpper());
                });
                cl->addWidget(sw);
            } else if (p.type == QLatin1String("xy")) {
                auto *xy = new XYPadWidget(p.minVal, p.maxVal, card);
                xy->setXY(p.value, p.valueY);
                connect(xy, &XYPadWidget::gestureStarted, this, [this, p]() {
                    m_builder->beginEditGesture(QStringLiteral("Edit %1").arg(p.label));
                });
                connect(xy, &XYPadWidget::valueChanged, this, [this, pid](double x, double y) {
                    m_builder->setParamXY(pid, x, y);
                });
                connect(xy, &XYPadWidget::gestureEnded, this, [this]() { m_builder->endEditGesture(); });
                cl->addWidget(xy);
            } else if (p.type == QLatin1String("file")) {
                auto *slot = new FileDropSlot(p.filePath, [this, pid](const QString &rel) {
                    m_builder->setParamFileDirect(pid, rel);
                }, card);
                cl->addWidget(slot);
                auto *fbtns = new QHBoxLayout();
                auto *bBrowse = new QPushButton(QStringLiteral("Browse…"), card);
                auto *bClear = new QPushButton(QStringLiteral("Clear"), card);
                connect(bBrowse, &QPushButton::clicked, this, [this, pid]() { m_builder->setParamFileDialog(pid); });
                connect(bClear, &QPushButton::clicked, this, [this, pid]() { m_builder->clearParamFile(pid); });
                fbtns->addWidget(bBrowse);
                fbtns->addWidget(bClear);
                cl->addLayout(fbtns);
            }

            sec->contentLayout()->addWidget(card);
        }
        m_layout->addWidget(sec);
    }

    addMaskSection(m_layout);
    addModelSection(m_layout);
}

void InspectorPanel::addMaskSection(QVBoxLayout *parent) {
    if (!m_mask) return;
    auto *sec = new CollapsibleSection(QStringLiteral("2D Masking"), m_mask->hasActiveMask());
    auto *modes = new QHBoxLayout();
    modes->setSpacing(3);
    for (const auto &pair : { std::pair{ "None", "none" }, std::pair{ "Brush", "paint" },
                              std::pair{ "Circle", "circle" }, std::pair{ "Rect", "rect" } }) {
        auto *b = new QPushButton(QString::fromUtf8(pair.first));
        b->setCheckable(true);
        const QString modeKey = QString::fromUtf8(pair.second);
        b->setChecked(m_mask->maskMode() == modeKey);
        b->setFixedHeight(22);
        connect(b, &QPushButton::clicked, this, [this, modeKey]() {
            m_mask->setMaskMode(modeKey);
            m_mask->setPaintMode(modeKey == QLatin1String("paint"));
            m_builder->setLayerProp(m_builder->selectedLayerId(), QStringLiteral("maskType"), modeKey);
        });
        modes->addWidget(b);
    }
    sec->contentLayout()->addLayout(modes);

    auto *invChk = new QCheckBox(QStringLiteral("Invert Mask"));
    invChk->setChecked(m_mask->invertMask());
    connect(invChk, &QCheckBox::toggled, this, [this](bool on) {
        m_mask->setInvertMask(on);
        if (m_builder) m_builder->setLayerProp(m_builder->selectedLayerId(), QStringLiteral("maskInvert"), on);
    });
    sec->contentLayout()->addWidget(invChk);

    if (m_mask->paintMode() || m_mask->maskMode() == QLatin1String("paint")) {
        auto *tools = new QHBoxLayout();
        auto *bBrush = new QPushButton(StudioIcons::get(QStringLiteral("brush"), QColor("#00e5ff"), 12), QStringLiteral("Brush"));
        auto *bErase = new QPushButton(StudioIcons::get(QStringLiteral("eraser"), QColor("#ff2a85"), 12), QStringLiteral("Eraser"));
        bBrush->setCheckable(true); bErase->setCheckable(true);
        bBrush->setChecked(!m_mask->eraserMode());
        bErase->setChecked(m_mask->eraserMode());
        connect(bBrush, &QPushButton::clicked, this, [this]() { m_mask->setPaintMode(true); m_mask->setEraserMode(false); });
        connect(bErase, &QPushButton::clicked, this, [this]() { m_mask->setPaintMode(true); m_mask->setEraserMode(true); });
        tools->addWidget(bBrush);
        tools->addWidget(bErase);
        sec->contentLayout()->addLayout(tools);

        auto *sz = new ScrubSpinSlider(0.01, 0.45, m_mask->brushSize(), 0.09, 0.01);
        connect(sz, &ScrubSpinSlider::gestureStarted, this, [this]() { m_builder->beginEditGesture(QStringLiteral("Mask Brush Size")); });
        connect(sz, &ScrubSpinSlider::valueChanged, m_mask, &MaskPainter::setBrushSize);
        connect(sz, &ScrubSpinSlider::gestureEnded, this, [this]() { m_builder->endEditGesture(); });
        sec->contentLayout()->addWidget(makeRow(QStringLiteral("Brush Size"), sz));

        auto *hd = new ScrubSpinSlider(0.0, 0.98, m_mask->brushHardness(), 0.45, 0.02);
        connect(hd, &ScrubSpinSlider::gestureStarted, this, [this]() { m_builder->beginEditGesture(QStringLiteral("Mask Hardness")); });
        connect(hd, &ScrubSpinSlider::valueChanged, m_mask, &MaskPainter::setBrushHardness);
        connect(hd, &ScrubSpinSlider::gestureEnded, this, [this]() { m_builder->endEditGesture(); });
        sec->contentLayout()->addWidget(makeRow(QStringLiteral("Hardness"), hd));

        auto *op = new ScrubSpinSlider(0.05, 1.0, m_mask->brushOpacity(), 0.85, 0.02);
        connect(op, &ScrubSpinSlider::gestureStarted, this, [this]() { m_builder->beginEditGesture(QStringLiteral("Mask Opacity")); });
        connect(op, &ScrubSpinSlider::valueChanged, m_mask, &MaskPainter::setBrushOpacity);
        connect(op, &ScrubSpinSlider::gestureEnded, this, [this]() { m_builder->endEditGesture(); });
        sec->contentLayout()->addWidget(makeRow(QStringLiteral("Opacity"), op));

        auto *clrRow = new QHBoxLayout();
        auto *bWhite = new QPushButton(QStringLiteral("Fill Visible"));
        auto *bBlack = new QPushButton(QStringLiteral("Fill Hidden"));
        connect(bWhite, &QPushButton::clicked, this, [this]() { m_mask->clearMask(255); });
        connect(bBlack, &QPushButton::clicked, this, [this]() { m_mask->clearMask(0); });
        clrRow->addWidget(bWhite);
        clrRow->addWidget(bBlack);
        sec->contentLayout()->addLayout(clrRow);
    }

    if (m_mask->maskMode() == QLatin1String("circle") || m_mask->maskMode() == QLatin1String("rect")) {
        auto *fe = new ScrubSpinSlider(0.0, 0.45, m_mask->shapeFeather(), 0.14, 0.01);
        connect(fe, &ScrubSpinSlider::gestureStarted, this, [this]() { m_builder->beginEditGesture(QStringLiteral("Mask Feather")); });
        connect(fe, &ScrubSpinSlider::valueChanged, m_mask, &MaskPainter::setShapeFeather);
        connect(fe, &ScrubSpinSlider::gestureEnded, this, [this]() { m_builder->endEditGesture(); });
        sec->contentLayout()->addWidget(makeRow(QStringLiteral("Feather"), fe));

        auto *ex = new ScrubSpinSlider(-0.35, 0.35, m_mask->shapeExpansion(), 0.0, 0.01);
        connect(ex, &ScrubSpinSlider::gestureStarted, this, [this]() { m_builder->beginEditGesture(QStringLiteral("Mask Expansion")); });
        connect(ex, &ScrubSpinSlider::valueChanged, m_mask, &MaskPainter::setShapeExpansion);
        connect(ex, &ScrubSpinSlider::gestureEnded, this, [this]() { m_builder->endEditGesture(); });
        sec->contentLayout()->addWidget(makeRow(QStringLiteral("Expansion"), ex));
    }

    auto *ioRow = new QHBoxLayout();
    auto *bLoad = new QPushButton(QStringLiteral("Load PNG…"));
    auto *bSave = new QPushButton(QStringLiteral("Save to Assets"));
    connect(bLoad, &QPushButton::clicked, this, [this]() {
        const QString p = QFileDialog::getOpenFileName(this, QStringLiteral("Load Mask PNG"), QString(),
                                                       QStringLiteral("Images (*.png *.jpg *.bmp *.webp)"));
        if (!p.isEmpty() && m_mask->loadMaskImage(p)) {
            m_builder->setLayerProp(m_builder->selectedLayerId(), QStringLiteral("maskType"), QStringLiteral("image"));
        }
    });
    connect(bSave, &QPushButton::clicked, this, [this]() {
        const QString out = m_builder->maskOutputPath(m_builder->selectedLayerId());
        if (!out.isEmpty() && m_mask->saveMaskPng(out)) {
            m_builder->registerSavedMask(m_builder->selectedLayerId(), out);
            m_builder->logMessage(QStringLiteral("info"), QStringLiteral("Saved mask PNG to /assets/masks/."));
        }
    });
    ioRow->addWidget(bLoad);
    ioRow->addWidget(bSave);
    sec->contentLayout()->addLayout(ioRow);
    parent->addWidget(sec);
}

void InspectorPanel::addModelSection(QVBoxLayout *parent) {
    const bool hasModel = !m_builder->activeModelPath().isEmpty();
    auto *sec = new CollapsibleSection(QStringLiteral("3D Model Overlay"), hasModel, hasModel ? QStringLiteral("ACTIVE") : QString());
    const auto &cfg = m_builder->modelCfg();

    auto *rm = new QComboBox();
    rm->addItems({ QStringLiteral("hologram"), QStringLiteral("solid"), QStringLiteral("wireframe"), QStringLiteral("points") });
    rm->setCurrentText(cfg.renderMode);
    connect(rm, &QComboBox::currentTextChanged, this, [this](const QString &v) {
        m_builder->setModelProp(QStringLiteral("renderMode"), v);
    });
    sec->contentLayout()->addWidget(makeRow(QStringLiteral("Render Mode"), rm));

    auto addPropSlider = [&](const QString &label, const QString &key, double minV, double maxV, double val, double def, double step) {
        auto *sl = new ScrubSpinSlider(minV, maxV, val, def, step);
        connect(sl, &ScrubSpinSlider::gestureStarted, this, [this, label]() {
            m_builder->beginEditGesture(QStringLiteral("Model %1").arg(label));
        });
        connect(sl, &ScrubSpinSlider::valueChanged, this, [this, key](double v) {
            m_builder->setModelProp(key, v);
        });
        connect(sl, &ScrubSpinSlider::gestureEnded, this, [this]() { m_builder->endEditGesture(); });
        sec->contentLayout()->addWidget(makeRow(label, sl));
    };

    addPropSlider(QStringLiteral("Scale"), QStringLiteral("scale"), 0.1, 4.0, cfg.scale, 1.0, 0.05);
    addPropSlider(QStringLiteral("Spin Speed"), QStringLiteral("spinSpeed"), -4.0, 4.0, cfg.spinSpeed, 0.55, 0.05);
    addPropSlider(QStringLiteral("Audio Pulse"), QStringLiteral("audioPulse"), 0.0, 2.0, cfg.audioPulse, 0.35, 0.05);
    addPropSlider(QStringLiteral("Pos X"), QStringLiteral("posX"), -1.0, 1.0, cfg.posX, 0.0, 0.02);
    addPropSlider(QStringLiteral("Pos Y"), QStringLiteral("posY"), -1.0, 1.0, cfg.posY, 0.0, 0.02);
    addPropSlider(QStringLiteral("Tilt X"), QStringLiteral("tiltX"), -1.5, 1.5, cfg.tiltX, 0.25, 0.05);
    addPropSlider(QStringLiteral("Opacity"), QStringLiteral("opacity"), 0.05, 1.0, cfg.opacity, 0.92, 0.02);

    auto *c1 = new ColorSwatchButton(QColor(cfg.primaryColor));
    connect(c1, &ColorSwatchButton::colorChanged, this, [this](const QColor &c) {
        m_builder->setModelProp(QStringLiteral("primaryColor"), c.name(QColor::HexRgb).toUpper());
    });
    sec->contentLayout()->addWidget(makeRow(QStringLiteral("Primary"), c1));

    auto *c2 = new ColorSwatchButton(QColor(cfg.secondaryColor));
    connect(c2, &ColorSwatchButton::colorChanged, this, [this](const QColor &c) {
        m_builder->setModelProp(QStringLiteral("secondaryColor"), c.name(QColor::HexRgb).toUpper());
    });
    sec->contentLayout()->addWidget(makeRow(QStringLiteral("Secondary"), c2));

    auto *bImportModel = new QPushButton(StudioIcons::get(QStringLiteral("upload"), QColor("#00e5ff"), 13),
                                         QStringLiteral("Import .obj / .glb / .stl…"));
    connect(bImportModel, &QPushButton::clicked, this, [this]() { m_builder->addAssetDialog(QStringLiteral("model")); });
    sec->contentLayout()->addWidget(bImportModel);
    parent->addWidget(sec);
}
