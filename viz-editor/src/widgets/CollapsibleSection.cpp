#include "CollapsibleSection.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QVBoxLayout>
#include <functional>

namespace {
class ClickableHeader final : public QFrame {
public:
    explicit ClickableHeader(std::function<void()> onClick, QWidget *parent = nullptr)
        : QFrame(parent), m_onClick(std::move(onClick)) {
        setCursor(Qt::PointingHandCursor);
        setStyleSheet(QStringLiteral(
            "QFrame { background: #1a1f2c; border: 1px solid #242b3c; border-radius: 4px; }"
            "QFrame:hover { background: #202737; border-color: #313b52; }"));
    }

protected:
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton && m_onClick) {
            m_onClick();
            e->accept();
            return;
        }
        QFrame::mousePressEvent(e);
    }

private:
    std::function<void()> m_onClick;
};
} // namespace

CollapsibleSection::CollapsibleSection(const QString &title, bool expanded,
                                       const QString &badge, QWidget *parent)
    : QWidget(parent),
      m_expanded(expanded),
      m_title(title) {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 2);
    root->setSpacing(0);

    auto *headerBar = new ClickableHeader([this]() { setExpanded(!m_expanded); }, this);
    headerBar->setFixedHeight(24);
    auto *hLayout = new QHBoxLayout(headerBar);
    hLayout->setContentsMargins(8, 0, 6, 0);
    hLayout->setSpacing(6);

    m_chevronLbl = new QLabel(headerBar);
    m_chevronLbl->setStyleSheet(QStringLiteral("color: #00e5ff; font-size: 10px; border: none; background: transparent;"));
    m_chevronLbl->setFixedWidth(10);
    m_chevronLbl->setAttribute(Qt::WA_TransparentForMouseEvents);
    hLayout->addWidget(m_chevronLbl);

    m_titleLbl = new QLabel(m_title.toUpper(), headerBar);
    m_titleLbl->setStyleSheet(QStringLiteral(
        "color: #c9d2e3; font-size: 10px; font-weight: 700; letter-spacing: 0.7px; border: none; background: transparent;"));
    m_titleLbl->setAttribute(Qt::WA_TransparentForMouseEvents);
    hLayout->addWidget(m_titleLbl, 1);

    m_badgeLabel = new QLabel(badge, headerBar);
    m_badgeLabel->setStyleSheet(QStringLiteral(
        "QLabel { background: #0f1219; color: #8c9ab3; border: none; border-radius: 3px; "
        "padding: 1px 6px; font-size: 9px; font-weight: 600; }"));
    m_badgeLabel->setVisible(!badge.isEmpty());
    m_badgeLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    hLayout->addWidget(m_badgeLabel);

    root->addWidget(headerBar);

    m_contentWidget = new QWidget(this);
    m_contentWidget->setStyleSheet(QStringLiteral("QWidget { background: transparent; }"));
    m_contentLayout = new QVBoxLayout(m_contentWidget);
    m_contentLayout->setContentsMargins(6, 6, 6, 6);
    m_contentLayout->setSpacing(5);
    root->addWidget(m_contentWidget);

    setExpanded(expanded);
}

void CollapsibleSection::setExpanded(bool expanded) {
    m_expanded = expanded;
    m_chevronLbl->setText(m_expanded ? QStringLiteral("▾") : QStringLiteral("▸"));
    m_titleLbl->setText(m_title.toUpper());
    m_contentWidget->setVisible(m_expanded);
}

void CollapsibleSection::setBadge(const QString &text) {
    m_badgeLabel->setText(text);
    m_badgeLabel->setVisible(!text.isEmpty());
}

void CollapsibleSection::setTitle(const QString &text) {
    m_title = text;
    m_titleLbl->setText(m_title.toUpper());
}
