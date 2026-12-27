#pragma once

#include <QWidget>

class QListWidget;
class QPushButton;
class ShaderBuilder;

// Console & GLSL Compiler Error Log with severity filters and clickable line jumps.
class ConsolePanel : public QWidget {
    Q_OBJECT

public:
    explicit ConsolePanel(ShaderBuilder *builder, QWidget *parent = nullptr);
    void refresh();

signals:
    void jumpToShaderLine(int oneBasedLine);

private:
    ShaderBuilder *m_builder = nullptr;
    QListWidget *m_list = nullptr;
    QPushButton *m_fAll = nullptr;
    QPushButton *m_fErr = nullptr;
    QPushButton *m_fInfo = nullptr;
    QString m_filter = QStringLiteral("all");
};
