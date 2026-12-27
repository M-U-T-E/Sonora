#pragma once

#include <QWidget>

class QLabel;
class QVBoxLayout;

// Unreal / Unity Inspector accordion group with left-aligned clickable header, chevron, title & badge.
class CollapsibleSection : public QWidget {
    Q_OBJECT

public:
    explicit CollapsibleSection(const QString &title, bool expanded = true,
                                const QString &badge = QString(), QWidget *parent = nullptr);

    QVBoxLayout *contentLayout() const { return m_contentLayout; }
    void setExpanded(bool expanded);
    bool isExpanded() const { return m_expanded; }
    void setBadge(const QString &text);
    void setTitle(const QString &text);

private:
    QLabel *m_chevronLbl = nullptr;
    QLabel *m_titleLbl = nullptr;
    QLabel *m_badgeLabel = nullptr;
    QWidget *m_contentWidget = nullptr;
    QVBoxLayout *m_contentLayout = nullptr;
    bool m_expanded = true;
    QString m_title;
};
