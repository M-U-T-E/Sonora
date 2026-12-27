#pragma once

#include <QDialog>

class ShaderBuilder;

// Visual 4x2 starter template gallery dialog for creating new .sonoraviz projects.
class TemplatePickerDialog : public QDialog {
    Q_OBJECT

public:
    explicit TemplatePickerDialog(ShaderBuilder *builder, QWidget *parent = nullptr);
    QString selectedTemplateId() const { return m_selectedId; }

private:
    QString m_selectedId;
};
