#include "AudioPanel.h"
#include "AudioPipeline.h"
#include "LiveBridge.h"
#include "widgets/AudioFftWidget.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

AudioPanel::AudioPanel(AudioPipeline *audio, LiveBridge *bridge, QWidget *parent)
    : QWidget(parent),
      m_audio(audio),
      m_bridge(bridge) {
    setObjectName(QStringLiteral("PanelSurface"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(8, 6, 8, 6);
    root->setSpacing(6);

    auto *top = new QHBoxLayout();
    m_bridgeLbl = new QLabel(QStringLiteral("● Idle Simulation"), this);
    m_bridgeLbl->setStyleSheet(QStringLiteral("color: #f59e0b; font-weight: 600; font-size: 11px;"));
    top->addWidget(m_bridgeLbl);
    top->addStretch();

    m_metricsLbl = new QLabel(QStringLiteral("VOL 0.00  BEAT 0.00"), this);
    m_metricsLbl->setStyleSheet(QStringLiteral("font-family: Consolas; color: #9aa5ba; font-size: 11px;"));
    top->addWidget(m_metricsLbl);
    root->addLayout(top);

    m_fft = new AudioFftWidget(audio, false, this);
    root->addWidget(m_fft, 1);
}

void AudioPanel::tick(double dtSec) {
    m_fft->tick(dtSec);
    if (m_bridge) {
        if (m_bridge->connected()) {
            m_bridgeLbl->setText(m_bridge->playing()
                                     ? QStringLiteral("● Connected to Sonora — Playing")
                                     : QStringLiteral("● Connected to Sonora — Paused"));
            m_bridgeLbl->setStyleSheet(QStringLiteral("color: #22d391; font-weight: 600; font-size: 11px;"));
        } else {
            m_bridgeLbl->setText(QStringLiteral("● Standalone Idle Breathing (Open SonoraApp to link)"));
            m_bridgeLbl->setStyleSheet(QStringLiteral("color: #9aa5ba; font-weight: 600; font-size: 11px;"));
        }
    }
    if (m_audio) {
        m_metricsLbl->setText(QStringLiteral("BASS %1  MID %2  HIGH %3  VOL %4  BEAT %5")
                                  .arg(m_audio->bass(), 0, 'f', 2)
                                  .arg(m_audio->mid(), 0, 'f', 2)
                                  .arg(m_audio->high(), 0, 'f', 2)
                                  .arg(m_audio->volume(), 0, 'f', 2)
                                  .arg(m_audio->beat(), 0, 'f', 2));
    }
}
