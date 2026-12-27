#pragma once

#include <QDialog>

class ShaderBuilder;

// Modal dialog to add a custom live parameter (float/bool/choice/color/xy/file) or view SHADER_SPEC.md.
class AddParamDialog : public QDialog {
    Q_OBJECT

public:
    explicit AddParamDialog(ShaderBuilder *builder, QWidget *parent = nullptr);
};

class ShaderSpecDialog : public QDialog {
    Q_OBJECT

public:
    explicit ShaderSpecDialog(QWidget *parent = nullptr);
};
