#include "TransportBar.h"
#include "AudioPipeline.h"
#include "LiveBridge.h"
#include "ui/StudioIcons.h"
#include "widgets/AudioFftWidget.h"
#include "widgets/WaveformScrubWidget.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>
#include <cmath>

TransportBar::TransportBar(AudioPipeline *audio, LiveBridge *bridge, QWidget *parent)
    : QFrame(parent),
      m_audio(audio),
      m_bridge(bridge) {
    setObjectName(QStringLiteral("TransportBar"));
    setFixedHeight(46);

    auto *hl = new QHBoxLayout(this);
    hl->setContentsMargins(10, 4, 10, 4);
    hl->setSpacing(10);

    m_btnPlay = new QPushButton(StudioIcons::get(QStringLiteral("pause"), QColor("#061018"), 14), QString(), this);
    m_btnPlay->setObjectName(QStringLiteral("PrimaryButton"));
    m_btnPlay->setFixedSize(30, 30);
    m_btnPlay->setToolTip(QStringLiteral("Play / Pause Preview (Space)"));
    hl->addWidget(m_btnPlay);

    m_btnLoop = new QPushButton(StudioIcons::get(QStringLiteral("loop"), QColor("#cbd5e1"), 14), QString(), this);
    m_btnLoop->setObjectName(QStringLiteral("FlatIconButton"));
    m_btnLoop->setCheckable(true);
    m_btnLoop->setChecked(true);
    m_btnLoop->setFixedSize(26, 26);
    m_btnLoop->setToolTip(QStringLiteral("Loop Timeline Preview"));
    hl->addWidget(m_btnLoop);

    auto *meta = new QVBoxLayout();
    meta->setContentsMargins(0, 0, 0, 0);
    meta->setSpacing(0);
    m_trackTitle = new QLabel(QStringLiteral("Idle Preview Signal"), this);
    m_trackTitle->setStyleSheet(QStringLiteral("font-weight: 600; font-size: 11px; color: #e6eaf2;"));
    m_trackTitle->setFixedWidth(155);
    m_trackArtist = new QLabel(QStringLiteral("Waiting for SonoraApp"), this);
    m_trackArtist->setStyleSheet(QStringLiteral("font-size: 10px; color: #6c7790;"));
    m_trackArtist->setFixedWidth(155);
    meta->addWidget(m_trackTitle);
    meta->addWidget(m_trackArtist);
    hl->addLayout(meta);

    m_scrub = new WaveformScrubWidget(this);
    hl->addWidget(m_scrub, 1);

    m_beatDot = new QLabel(QStringLiteral("● BEAT"), this);
    m_beatDot->setStyleSheet(QStringLiteral("font-family: Consolas; font-size: 10px; color: #566278; font-weight: 700;"));
    hl->addWidget(m_beatDot);

    m_volume = new QSlider(Qt::Horizontal, this);
    m_volume->setRange(0, 100);
    m_volume->setValue(85);
    m_volume->setFixedWidth(78);
    m_volume->setToolTip(QStringLiteral("Preview Audio Reactivity Gain"));
    hl->addWidget(m_volume);

    m_miniFft = new AudioFftWidget(audio, true, this);
    hl->addWidget(m_miniFft);

    m_btnLive = new QPushButton(QStringLiteral("Live Sync"), this);
    m_btnLive->setCheckable(true);
    m_btnLive->setChecked(bridge ? bridge->liveSyncEnabled() : true);
    m_btnLive->setToolTip(QStringLiteral("Mirror live preview directly into SonoraApp"));
    m_btnLive->setFixedHeight(24);
    hl->addWidget(m_btnLive);

    connect(m_btnPlay, &QPushButton::clicked, this, [this]() {
        m_playing = !m_playing;
        m_btnPlay->setIcon(StudioIcons::get(m_playing ? QStringLiteral("pause") : QStringLiteral("play"),
                                            QColor("#061018"), 14));
        emit playToggled(m_playing);
    });
    connect(m_btnLoop, &QPushButton::toggled, this, [this](bool on) { m_loop = on; });
    connect(m_scrub, &WaveformScrubWidget::seekRequested, this, [this](double norm) {
        m_simProgress = norm;
        emit seekRequested(norm);
    });
    connect(m_btnLive, &QPushButton::toggled, this, [this](bool on) {
        if (m_bridge) m_bridge->setLiveSyncEnabled(on);
    });
}

double TransportBar::progress() const {
    return m_simProgress;
}

double TransportBar::volumeFactor() const {
    return m_volume ? (m_volume->value() / 100.0) : 1.0;
}

void TransportBar::tick(double dtSec) {
    if (m_playing) {
        m_simProgress += dtSec * 0.008;
        if (m_simProgress > 1.0) m_simProgress = m_loop ? 0.0 : 1.0;
        m_scrub->setProgress(m_simProgress);
    }
    if (m_audio) {
        const double beat = m_audio->beat();
        m_scrub->setBeatEnergy(beat);
        m_beatDot->setStyleSheet(QStringLiteral("font-family: Consolas; font-size: 10px; font-weight: 700; color: %1;")
                                     .arg(beat > 0.35 ? QStringLiteral("#ff2a85") : QStringLiteral("#4c566d")));
    }
    if (m_bridge && m_bridge->connected()) {
        const QString t = m_bridge->trackTitle();
        const QString a = m_bridge->trackArtist();
        m_trackTitle->setText(t.isEmpty() ? QStringLiteral("Sonora Live Audio") : t);
        m_trackArtist->setText(a.isEmpty() ? QStringLiteral("Linked via Pipe") : a);
    } else {
        m_trackTitle->setText(QStringLiteral("Idle Preview Signal"));
        m_trackArtist->setText(QStringLiteral("Launch Sonora for live audio"));
    }
    m_miniFft->tick(dtSec);
}
