#include "ViewportPanel.h"
#include "MaskPainter.h"
#include "RhiViewportWidget.h"
#include "ShaderBuilder.h"
#include "StudioIcons.h"

#include <QComboBox>
#include <QDateTime>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QVBoxLayout>
#include <algorithm>

namespace {
class ViewportOverlay final : public QWidget {
public:
    explicit ViewportOverlay(RhiViewportWidget *vp, MaskPainter *mask, QWidget *parent = nullptr)
        : QWidget(parent), m_vp(vp), m_mask(mask) {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
    }

    bool cleanOutput = false;
    bool showTitle = false;
    bool showProgress = false;
    bool showClock = false;
    double titleOpacity = 1.0;
    double progressOpacity = 1.0;
    double clockOpacity = 1.0;
    QString title;
    QString artist;
    double progress = 0.0;

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const int w = width();
        const int h = height();

        // HUD Layers preview (respects per-layer opacity)
        if (showTitle && (!title.isEmpty() || !artist.isEmpty())) {
            p.setOpacity(std::clamp(titleOpacity, 0.0, 1.0));
            const QString mainText = title.isEmpty() ? QStringLiteral("Sonora Preview Track") : title;
            const QString subText = artist.isEmpty() ? QStringLiteral("Ambient Idle Signal") : artist;
            QFont f1 = font();
            f1.setPointSize(16);
            f1.setBold(true);
            p.setFont(f1);
            p.setPen(QColor(0, 0, 0, 140));
            p.drawText(QRect(26, h - 78, w - 52, 28), Qt::AlignLeft | Qt::AlignVCenter, mainText);
            p.setPen(QColor(255, 255, 255, 235));
            p.drawText(QRect(24, h - 80, w - 52, 28), Qt::AlignLeft | Qt::AlignVCenter, mainText);

            QFont f2 = font();
            f2.setPointSize(11);
            p.setFont(f2);
            p.setPen(QColor(0, 229, 255, 210));
            p.drawText(QRect(24, h - 54, w - 52, 20), Qt::AlignLeft | Qt::AlignVCenter, subText);
        }

        if (showProgress) {
            p.setOpacity(std::clamp(progressOpacity, 0.0, 1.0));
            const QRectF bar(24, h - 26, std::max(80, w - 48), 4);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 255, 255, 50));
            p.drawRoundedRect(bar, 2, 2);
            p.setBrush(QColor(0, 229, 255, 230));
            p.drawRoundedRect(QRectF(bar.left(), bar.top(), bar.width() * std::clamp(progress, 0.0, 1.0), bar.height()), 2, 2);
        }

        if (showClock) {
            p.setOpacity(std::clamp(clockOpacity, 0.0, 1.0));
            QFont fc = font();
            fc.setFamily(QStringLiteral("Consolas"));
            fc.setPointSize(13);
            fc.setBold(true);
            p.setFont(fc);
            const QString clk = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
            p.setPen(QColor(255, 255, 255, 215));
            p.drawText(QRect(18, 14, 140, 26), Qt::AlignLeft | Qt::AlignVCenter, clk);
        }
        p.setOpacity(1.0);

        // Mask paint brush cursor ring (hidden in Clean Output)
        if (!cleanOutput && m_mask && m_mask->paintMode() && m_vp && m_vp->cursorInside()) {
            const QPointF n = m_vp->cursorNorm();
            const double cx = n.x() * w;
            const double cy = n.y() * h;
            const double rad = std::max(5.0, m_mask->brushSize() * std::min(w, h) * 0.5);
            const QColor col = m_mask->eraserMode() ? QColor(255, 70, 120, 220) : QColor(0, 229, 255, 220);
            p.setPen(QPen(col, 1.5, Qt::SolidLine));
            p.setBrush(QColor(col.red(), col.green(), col.blue(), 26));
            p.drawEllipse(QPointF(cx, cy), rad, rad);
        }
    }

private:
    RhiViewportWidget *m_vp = nullptr;
    MaskPainter *m_mask = nullptr;
};
} // namespace

ViewportPanel::ViewportPanel(ShaderBuilder *builder, AudioPipeline *audio,
                             MaskPainter *mask, LiveBridge *bridge,
                             QWidget *parent)
    : QWidget(parent),
      m_builder(builder),
      m_mask(mask) {
    setStyleSheet(QStringLiteral("background-color: #090b10;"));
    m_viewport = new RhiViewportWidget(builder, audio, mask, bridge, this);

    auto *ov = new ViewportOverlay(m_viewport, mask, this);
    m_overlay = ov;

    // Floating minimal top-right toolbar
    m_toolbar = new QFrame(this);
    m_toolbar->setObjectName(QStringLiteral("FloatingToolbar"));
    auto *tl = new QHBoxLayout(m_toolbar);
    tl->setContentsMargins(6, 4, 6, 4);
    tl->setSpacing(4);

    m_btn2d = new QPushButton(QStringLiteral("2D"), m_toolbar);
    m_btn2d->setObjectName(QStringLiteral("SegmentedLeft"));
    m_btn2d->setCheckable(true);
    m_btn2d->setChecked(true);
    m_btn2d->setFixedHeight(22);

    m_btn3d = new QPushButton(QStringLiteral("3D"), m_toolbar);
    m_btn3d->setObjectName(QStringLiteral("SegmentedRight"));
    m_btn3d->setCheckable(true);
    m_btn3d->setFixedHeight(22);

    auto *segWrap = new QWidget(m_toolbar);
    auto *segL = new QHBoxLayout(segWrap);
    segL->setContentsMargins(0, 0, 0, 0);
    segL->setSpacing(0);
    segL->addWidget(m_btn2d);
    segL->addWidget(m_btn3d);
    tl->addWidget(segWrap);

    m_rigCombo = new QComboBox(m_toolbar);
    m_rigCombo->setToolTip(QStringLiteral("Camera Rig Preset"));
    m_rigCombo->addItem(QStringLiteral("Static"), QStringLiteral("static"));
    m_rigCombo->addItem(QStringLiteral("Slow Orbit"), QStringLiteral("slow_orbit"));
    m_rigCombo->addItem(QStringLiteral("Audio Shake"), QStringLiteral("audio_shake"));
    m_rigCombo->addItem(QStringLiteral("Bass FOV"), QStringLiteral("bass_fov_punch"));
    m_rigCombo->addItem(QStringLiteral("Parallax"), QStringLiteral("mouse_parallax"));
    m_rigCombo->setFixedWidth(96);
    m_rigCombo->setFixedHeight(22);
    tl->addWidget(m_rigCombo);

    auto styleIconBtn = [](QPushButton *b) {
        b->setObjectName(QStringLiteral("FlatIconButton"));
        b->setStyleSheet(QStringLiteral(
            "QPushButton { padding: 0px; min-height: 22px; min-width: 24px; border-radius: 4px; "
            "background: transparent; border: 1px solid transparent; }"
            "QPushButton:hover { background: #252c3d; border-color: #323b50; }"
            "QPushButton:checked { background: rgba(0,229,255,34); border-color: #00b8d4; }"));
        b->setIconSize(QSize(14, 14));
        b->setFixedSize(24, 22);
    };

    m_btnOrbit = new QPushButton(StudioIcons::get(QStringLiteral("camera"), QColor("#cbd5e1"), 14), QString(), m_toolbar);
    styleIconBtn(m_btnOrbit);
    m_btnOrbit->setCheckable(true);
    m_btnOrbit->setToolTip(QStringLiteral("Auto-Orbit 3D Camera"));
    tl->addWidget(m_btnOrbit);

    m_btnResetCam = new QPushButton(StudioIcons::get(QStringLiteral("reset"), QColor("#cbd5e1"), 14), QString(), m_toolbar);
    styleIconBtn(m_btnResetCam);
    m_btnResetCam->setToolTip(QStringLiteral("Reset Camera (Home)"));
    tl->addWidget(m_btnResetCam);

    m_btnGrid = new QPushButton(StudioIcons::get(QStringLiteral("grid"), QColor("#cbd5e1"), 14), QString(), m_toolbar);
    styleIconBtn(m_btnGrid);
    m_btnGrid->setCheckable(true);
    m_btnGrid->setChecked(true);
    m_btnGrid->setToolTip(QStringLiteral("Toggle Viewport Grid & Guides"));
    tl->addWidget(m_btnGrid);

    m_btnClean = new QPushButton(StudioIcons::get(QStringLiteral("eye"), QColor("#cbd5e1"), 14), QString(), m_toolbar);
    styleIconBtn(m_btnClean);
    m_btnClean->setCheckable(true);
    m_btnClean->setToolTip(QStringLiteral("Clean Output Mode (F11)"));
    tl->addWidget(m_btnClean);

    m_btnDetach = new QPushButton(StudioIcons::get(QStringLiteral("detach"), QColor("#cbd5e1"), 14), QString(), m_toolbar);
    styleIconBtn(m_btnDetach);
    m_btnDetach->setToolTip(QStringLiteral("Detach Viewport to Floating Window"));
    tl->addWidget(m_btnDetach);

    m_resLabel = new QLabel(QStringLiteral("— · 60 FPS"), m_toolbar);
    m_resLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-family: Consolas; font-size: 10px; color: #8c99b2; padding: 0px 6px; }"));
    m_resLabel->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    tl->addWidget(m_resLabel);

    connect(m_btn2d, &QPushButton::clicked, this, [this]() {
        if (m_builder) m_builder->setCameraMode(QStringLiteral("2d"));
        setCameraMode(QStringLiteral("2d"));
        emit cameraModeChanged(QStringLiteral("2d"));
    });
    connect(m_btn3d, &QPushButton::clicked, this, [this]() {
        if (m_builder) m_builder->setCameraMode(QStringLiteral("3d"));
        setCameraMode(QStringLiteral("3d"));
        emit cameraModeChanged(QStringLiteral("3d"));
    });
    connect(m_rigCombo, &QComboBox::currentIndexChanged, this, [this]() {
        const QString rig = m_rigCombo->currentData().toString();
        m_viewport->setCameraRig(rig);
        if (m_builder) m_builder->setCameraRig(rig);
    });
    connect(m_btnOrbit, &QPushButton::toggled, this, [this](bool on) {
        m_viewport->setOrbitEnabled(on);
        if (m_builder) m_builder->setCameraOrbit(on);
    });
    connect(m_btnResetCam, &QPushButton::clicked, m_viewport, &RhiViewportWidget::resetCamera);
    connect(m_btnGrid, &QPushButton::toggled, m_viewport, &RhiViewportWidget::setShowGrid);
    connect(m_btnClean, &QPushButton::toggled, this, [this](bool on) {
        setCleanOutput(on);
        emit cleanOutputToggled(on);
    });
    connect(m_btnDetach, &QPushButton::clicked, this, &ViewportPanel::detachRequested);

    connect(m_viewport, &RhiViewportWidget::doubleClicked, this, &ViewportPanel::fullscreenRequested);
    connect(m_viewport, &RhiViewportWidget::telemetryUpdated, this, &ViewportPanel::setTelemetry);
    connect(m_viewport, &RhiViewportWidget::cursorMoved, m_overlay, [this]() { m_overlay->update(); });

    if (m_builder) {
        connect(m_builder, &ShaderBuilder::layersChanged, this, &ViewportPanel::refreshHudVisibility);
        connect(m_builder, &ShaderBuilder::cameraChanged, this, [this]() {
            setCameraMode(m_builder->cameraMode());
            const int rigIdx = m_rigCombo->findData(m_builder->cameraRig());
            if (rigIdx >= 0) {
                m_rigCombo->blockSignals(true);
                m_rigCombo->setCurrentIndex(rigIdx);
                m_rigCombo->blockSignals(false);
            }
            m_btnOrbit->blockSignals(true);
            m_btnOrbit->setChecked(m_builder->cameraOrbit());
            m_btnOrbit->blockSignals(false);
        });
        refreshHudVisibility();
    }
}

void ViewportPanel::setCleanOutput(bool clean) {
    m_cleanOutput = clean;
    m_viewport->setCleanOutput(clean);
    m_toolbar->setVisible(!clean);
    m_btnClean->blockSignals(true);
    m_btnClean->setChecked(clean);
    m_btnClean->blockSignals(false);
    auto *ov = static_cast<ViewportOverlay *>(m_overlay);
    ov->cleanOutput = clean;
    ov->update();
}

void ViewportPanel::setCameraMode(const QString &mode) {
    const bool is3d = (mode.toLower() == QLatin1String("3d"));
    m_btn2d->setChecked(!is3d);
    m_btn3d->setChecked(is3d);
    m_viewport->setCameraMode(is3d ? QStringLiteral("3d") : QStringLiteral("2d"));
}

void ViewportPanel::setTelemetry(double fps, double) {
    m_resLabel->setText(QStringLiteral("%1×%2 · %3 FPS")
                            .arg(m_viewport->width())
                            .arg(m_viewport->height())
                            .arg(qRound(fps)));
    m_toolbar->adjustSize();
    m_toolbar->move(std::max(8, width() - m_toolbar->width() - 10), 10);
}

void ViewportPanel::setHudState(const QString &title, const QString &artist, double progressNorm) {
    auto *ov = static_cast<ViewportOverlay *>(m_overlay);
    ov->title = title;
    ov->artist = artist;
    ov->progress = progressNorm;
    if (ov->showTitle || ov->showProgress || ov->showClock) ov->update();
}

void ViewportPanel::refreshHudVisibility() {
    bool title = false, prog = false, clk = false;
    double titleOp = 1.0, progOp = 1.0, clkOp = 1.0;
    if (m_builder) {
        for (const auto &l : m_builder->layerDefs()) {
            if (!l.visible) continue;
            if (l.type == QLatin1String("hud")) {
                const QString n = l.name.toLower();
                if (n.contains(QLatin1String("clock"))) { clk = true; clkOp = l.opacity; }
                else if (n.contains(QLatin1String("progress"))) { prog = true; progOp = l.opacity; }
                else { title = true; titleOp = l.opacity; }
            }
        }
    }
    auto *ov = static_cast<ViewportOverlay *>(m_overlay);
    ov->showTitle = title; ov->titleOpacity = titleOp;
    ov->showProgress = prog; ov->progressOpacity = progOp;
    ov->showClock = clk; ov->clockOpacity = clkOp;
    ov->update();
}

void ViewportPanel::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    repositionOverlays();
}

void ViewportPanel::repositionOverlays() {
    m_viewport->setGeometry(rect());
    m_overlay->setGeometry(rect());
    m_toolbar->adjustSize();
    m_toolbar->move(std::max(8, width() - m_toolbar->width() - 10), 10);
    m_overlay->raise();
    m_toolbar->raise();
}
