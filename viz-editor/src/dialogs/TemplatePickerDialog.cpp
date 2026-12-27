#include "TemplatePickerDialog.h"
#include "ShaderBuilder.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>
#include <cmath>

namespace {
class TemplateCard final : public QPushButton {
public:
    TemplateCard(const QVariantMap &info, QWidget *parent = nullptr)
        : QPushButton(parent),
          m_id(info.value(QStringLiteral("id")).toString()),
          m_title(info.value(QStringLiteral("name")).toString()),
          m_desc(info.value(QStringLiteral("desc")).toString()),
          m_tag(info.value(QStringLiteral("tag")).toString()),
          m_accent(info.value(QStringLiteral("c2"), info.value(QStringLiteral("c1"), QStringLiteral("#00e5ff"))).toString()),
          m_c1(info.value(QStringLiteral("c1"), QStringLiteral("#090b10")).toString()) {
        setCheckable(true);
        setFixedSize(210, 146);
        setCursor(Qt::PointingHandCursor);
    }

    QString templateId() const { return m_id; }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const QRectF r = rect().adjusted(1, 1, -1, -1);
        const QColor bg = isChecked() ? QColor(QStringLiteral("#1d283d")) : (underMouse() ? QColor(QStringLiteral("#1a2030")) : QColor(QStringLiteral("#131722")));
        const QColor border = isChecked() ? m_accent : (underMouse() ? QColor(QStringLiteral("#3a4560")) : QColor(QStringLiteral("#252b3b")));
        p.setPen(QPen(border, isChecked() ? 1.8 : 1.0));
        p.setBrush(bg);
        p.drawRoundedRect(r, 8, 8);

        // Stylized preview banner
        const QRectF art(r.left() + 8, r.top() + 8, r.width() - 16, 74);
        QLinearGradient g(art.topLeft(), art.bottomRight());
        g.setColorAt(0.0, QColor(m_c1.red(), m_c1.green(), m_c1.blue(), 88));
        g.setColorAt(1.0, QColor(m_accent.red(), m_accent.green(), m_accent.blue(), 75));
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawRoundedRect(art, 5, 5);

        // Minimal artwork per template
        p.setPen(QPen(m_accent, 2.0));
        const QPointF c = art.center();
        if (m_id.contains(QLatin1String("wave"))) {
            for (int x = 10; x < art.width() - 10; x += 6) {
                const double u = x / art.width();
                const double y1 = c.y() + std::sin(u * 14.0) * 18.0;
                const double y2 = c.y() + std::sin((u + 0.03) * 14.0) * 18.0;
                p.drawLine(QPointF(art.left() + x, y1), QPointF(art.left() + x + 6, y2));
            }
        } else if (m_id.contains(QLatin1String("radial")) || m_id.contains(QLatin1String("sandwich"))) {
            p.drawEllipse(c, 22, 22);
            for (int i = 0; i < 16; ++i) {
                const double a = i * 0.3927;
                const double r2 = 25 + (i % 3) * 5;
                p.drawLine(QPointF(c.x() + std::cos(a) * 22, c.y() + std::sin(a) * 22),
                           QPointF(c.x() + std::cos(a) * r2, c.y() + std::sin(a) * r2));
            }
        } else if (m_id.contains(QLatin1String("pillar")) || m_id.contains(QLatin1String("synth"))) {
            for (int i = -4; i <= 4; ++i) {
                const double bh = 14 + std::abs(5 - std::abs(i)) * 7;
                p.setBrush(QColor(m_accent.red(), m_accent.green(), m_accent.blue(), 170));
                p.drawRect(QRectF(c.x() + i * 16 - 4, art.bottom() - 10 - bh, 8, bh));
            }
        } else if (m_id.contains(QLatin1String("shader"))) {
            p.setFont(QFont(QStringLiteral("Consolas"), 16, QFont::Bold));
            p.drawText(art, Qt::AlignCenter, QStringLiteral("</ >"));
        } else if (m_id.contains(QLatin1String("3d"))) {
            p.drawPolygon(QPolygonF({ {c.x(), c.y() - 22}, {c.x() + 24, c.y()}, {c.x(), c.y() + 22}, {c.x() - 24, c.y()} }));
        } else {
            p.drawRect(art.adjusted(30, 18, -30, -18));
        }

        // Tag pill
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 150));
        p.drawRoundedRect(QRectF(art.right() - 40, art.top() + 6, 34, 16), 3, 3);
        p.setPen(m_accent);
        p.setFont(QFont(QStringLiteral("Segoe UI"), 8, QFont::Bold));
        p.drawText(QRectF(art.right() - 40, art.top() + 6, 34, 16), Qt::AlignCenter, m_tag.toUpper());

        // Title & description
        p.setPen(QColor(QStringLiteral("#e6eaf2")));
        p.setFont(QFont(QStringLiteral("Segoe UI"), 9, QFont::DemiBold));
        p.drawText(QRectF(r.left() + 10, art.bottom() + 8, r.width() - 20, 20), Qt::AlignLeft | Qt::AlignVCenter, m_title);

        p.setPen(QColor(QStringLiteral("#8390a8")));
        p.setFont(QFont(QStringLiteral("Segoe UI"), 8));
        p.drawText(QRectF(r.left() + 10, art.bottom() + 26, r.width() - 20, 30), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, m_desc);
    }

private:
    QString m_id;
    QString m_title;
    QString m_desc;
    QString m_tag;
    QColor m_accent;
    QColor m_c1;
};
} // namespace

TemplatePickerDialog::TemplatePickerDialog(ShaderBuilder *builder, QWidget *parent)
    : QDialog(parent) {
    setWindowTitle(QStringLiteral("New Project — Choose a Template"));
    setModal(true);
    setStyleSheet(QStringLiteral("QDialog { background: #10131b; }"));

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 14);
    root->setSpacing(12);

    auto *hdr = new QLabel(QStringLiteral("Start a New .sonoraviz Project"), this);
    hdr->setStyleSheet(QStringLiteral("font-size: 16px; font-weight: 700; color: #e6eaf2;"));
    root->addWidget(hdr);

    auto *sub = new QLabel(QStringLiteral("Every template uses portable GLSL 440 (.qsb) shaders with editable parameters and 2D masking."), this);
    sub->setStyleSheet(QStringLiteral("color: #7e8ba3; font-size: 11px;"));
    root->addWidget(sub);

    auto *grid = new QGridLayout();
    grid->setSpacing(10);

    const QVariantList tpls = builder ? builder->projectTemplates() : QVariantList{};
    QVector<TemplateCard *> cards;
    for (int i = 0; i < tpls.size(); ++i) {
        const QVariantMap info = tpls[i].toMap();
        auto *card = new TemplateCard(info, this);
        cards.append(card);
        grid->addWidget(card, i / 4, i % 4);
        if (i == 0) {
            card->setChecked(true);
            m_selectedId = card->templateId();
        }
        connect(card, &QPushButton::clicked, this, [this, cards, card]() {
            for (auto *c : cards) c->setChecked(c == card);
            m_selectedId = card->templateId();
        });
    }
    root->addLayout(grid);

    auto *btns = new QHBoxLayout();
    btns->addStretch();
    auto *cancel = new QPushButton(QStringLiteral("Cancel"), this);
    auto *create = new QPushButton(QStringLiteral("Create Project"), this);
    create->setObjectName(QStringLiteral("PrimaryButton"));
    create->setDefault(true);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(create, &QPushButton::clicked, this, &QDialog::accept);
    btns->addWidget(cancel);
    btns->addWidget(create);
    root->addLayout(btns);
}
