#pragma once

#include <QWidget>

class QListWidget;
class QTabWidget;
class QTreeWidget;
class ShaderBuilder;

// Photoshop/After Effects style Layer Stack & Hierarchy dock panel.
class LayerStackPanel : public QWidget {
    Q_OBJECT

public:
    explicit LayerStackPanel(ShaderBuilder *builder, QWidget *parent = nullptr);
    void refresh();

signals:
    void editShaderRequested();

private:
    void addLayerMenu();
    void removeSelected();
    void moveSelected(int delta);
    void duplicateSelected();

    ShaderBuilder *m_builder = nullptr;
    QTabWidget *m_tabs = nullptr;
    QListWidget *m_list = nullptr;
    QTreeWidget *m_hierarchy = nullptr;
    bool m_rebuilding = false;
};
