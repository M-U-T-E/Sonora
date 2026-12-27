#include "StudioDialogs.h"
#include "ShaderBuilder.h"
#include "widgets/ColorSwatchButton.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>

AddParamDialog::AddParamDialog(ShaderBuilder *builder, QWidget *parent)
    : QDialog(parent) {
    setWindowTitle(QStringLiteral("Add Live Shader Parameter"));
    setMinimumWidth(360);

    auto *root = new QVBoxLayout(this);
    auto *form = new QFormLayout();
    form->setSpacing(8);

    auto *typeCombo = new QComboBox(this);
    typeCombo->addItems({ QStringLiteral("float"), QStringLiteral("bool"), QStringLiteral("choice"),
                          QStringLiteral("color"), QStringLiteral("xy"), QStringLiteral("file") });
    auto *labelEdit = new QLineEdit(QStringLiteral("Intensity"), this);
    auto *groupEdit = new QLineEdit(QStringLiteral("Controls"), this);
    auto *minSpin = new QDoubleSpinBox(this); minSpin->setRange(-1000, 1000); minSpin->setValue(0.0);
    auto *maxSpin = new QDoubleSpinBox(this); maxSpin->setRange(-1000, 1000); maxSpin->setValue(2.0);
    auto *defSpin = new QDoubleSpinBox(this); defSpin->setRange(-1000, 1000); defSpin->setValue(1.0);
    auto *stepSpin = new QDoubleSpinBox(this); stepSpin->setRange(0.001, 100); stepSpin->setDecimals(3); stepSpin->setValue(0.05);
    auto *optsEdit = new QLineEdit(QStringLiteral("Option A|Option B|Option C"), this);
    auto *colorBtn = new ColorSwatchButton(QColor(QStringLiteral("#8B5CF6")), this);
    auto *exposedChk = new QCheckBox(QStringLiteral("Expose in Sonora player dock"), this);

    form->addRow(QStringLiteral("Type"), typeCombo);
    form->addRow(QStringLiteral("Label"), labelEdit);
    form->addRow(QStringLiteral("Group"), groupEdit);
    form->addRow(QStringLiteral("Min"), minSpin);
    form->addRow(QStringLiteral("Max"), maxSpin);
    form->addRow(QStringLiteral("Default"), defSpin);
    form->addRow(QStringLiteral("Step"), stepSpin);
    form->addRow(QStringLiteral("Options (|)"), optsEdit);
    form->addRow(QStringLiteral("Color"), colorBtn);
    form->addRow(QString(), exposedChk);
    root->addLayout(form);

    auto *btns = new QHBoxLayout();
    btns->addStretch();
    auto *cancel = new QPushButton(QStringLiteral("Cancel"), this);
    auto *ok = new QPushButton(QStringLiteral("Add Parameter"), this);
    ok->setObjectName(QStringLiteral("PrimaryButton"));
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(ok, &QPushButton::clicked, this, [this, builder, typeCombo, labelEdit, groupEdit,
                                               minSpin, maxSpin, defSpin, stepSpin, optsEdit,
                                               colorBtn, exposedChk]() {
        if (builder) {
            builder->addParam(typeCombo->currentText(),
                              labelEdit->text().trimmed().isEmpty() ? QStringLiteral("Param") : labelEdit->text().trimmed(),
                              groupEdit->text().trimmed().isEmpty() ? QStringLiteral("Controls") : groupEdit->text().trimmed(),
                              minSpin->value(), maxSpin->value(), defSpin->value(), stepSpin->value(),
                              optsEdit->text(), colorBtn->color().name(QColor::HexRgb).toUpper(),
                              exposedChk->isChecked());
        }
        accept();
    });
    btns->addWidget(cancel);
    btns->addWidget(ok);
    root->addLayout(btns);
}

ShaderSpecDialog::ShaderSpecDialog(QWidget *parent)
    : QDialog(parent) {
    setWindowTitle(QStringLiteral("Sonora Shader Contract v2 (SHADER_SPEC.md)"));
    resize(740, 560);

    auto *root = new QVBoxLayout(this);
    auto *viewer = new QTextBrowser(this);
    viewer->setStyleSheet(QStringLiteral("background: #0f1219; border: 1px solid #252b3b; padding: 10px; font-family: Consolas;"));
    QFile f(QStringLiteral(":/spec/SHADER_SPEC.md"));
    if (f.open(QIODevice::ReadOnly)) {
        viewer->setMarkdown(QString::fromUtf8(f.readAll()));
    } else {
        viewer->setPlainText(QStringLiteral("SHADER_SPEC.md resource not found."));
    }
    root->addWidget(viewer, 1);

    auto *close = new QPushButton(QStringLiteral("Close"), this);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    root->addWidget(close, 0, Qt::AlignRight);
}
