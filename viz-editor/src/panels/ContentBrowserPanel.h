#pragma once

#include <QWidget>

class QLineEdit;
class QListWidget;
class QPushButton;
class QTreeWidget;
class ShaderBuilder;

// Unreal/Unity-style Project Content Browser with folder tree, thumbnail grid / list toggle,
// OS drag-and-drop import, internal drag-out MIME, reference badges, rename, delete & purge.
class ContentBrowserPanel : public QWidget {
    Q_OBJECT

public:
    explicit ContentBrowserPanel(ShaderBuilder *builder, QWidget *parent = nullptr);
    void refresh();

signals:
    void openShaderRequested();

protected:
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;

private:
    void renameSelected();
    void deleteSelected();

    ShaderBuilder *m_builder = nullptr;
    QTreeWidget *m_tree = nullptr;
    QListWidget *m_grid = nullptr;
    QLineEdit *m_search = nullptr;
    QPushButton *m_btnView = nullptr;
    QPushButton *m_btnPurge = nullptr;
    QString m_activeFolder = QStringLiteral("all");
    bool m_gridMode = true;
};
