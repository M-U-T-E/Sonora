#pragma once

#include <QWidget>

class QLineEdit;
class QScrollArea;
class QVBoxLayout;
class ShaderBuilder;

// Categorized Effects & Generators Library with live search filter.
class EffectsLibraryPanel : public QWidget {
    Q_OBJECT

public:
    explicit EffectsLibraryPanel(ShaderBuilder *builder, QWidget *parent = nullptr);

private:
    void rebuild(const QString &filter);

    ShaderBuilder *m_builder = nullptr;
    QLineEdit *m_search = nullptr;
    QVBoxLayout *m_listLayout = nullptr;
};
