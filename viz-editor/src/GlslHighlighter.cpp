#include "GlslHighlighter.h"

#include <QColor>
#include <QFont>

GlslHighlighter::GlslHighlighter(QTextDocument *parent)
    : QSyntaxHighlighter(parent) {
    auto makeFmt = [](const char *hex, bool bold = false, bool italic = false) {
        QTextCharFormat f;
        f.setForeground(QColor(QString::fromLatin1(hex)));
        if (bold) f.setFontWeight(QFont::Bold);
        if (italic) f.setFontItalic(true);
        return f;
    };

    const auto kwFmt       = makeFmt("#ff5cb8", true);   // magenta keywords
    const auto typeFmt     = makeFmt("#00f0ff");         // cyan GLSL types
    const auto builtinFmt  = makeFmt("#7c9bff");         // blue-violet functions
    const auto uniformFmt  = makeFmt("#fde047");         // amber Sonora/Shadertoy uniforms
    const auto numFmt      = makeFmt("#fb923c");         // orange numbers
    const auto preprocFmt  = makeFmt("#c084fc", true);   // #version etc.
    const auto stringFmt   = makeFmt("#86efac");         // green strings
    const auto commentFmt  = makeFmt("#626b84", false, true);
    const auto annotFmt    = makeFmt("#00f0ff", true);   // @param / @range / @color

    // Preprocessor
    m_rules.push_back({ QRegularExpression(QStringLiteral(R"(^\s*#\w+.*$)")), preprocFmt });

    // Keywords
    const QStringList keywords = {
        "if", "else", "for", "while", "do", "break", "continue", "return",
        "const", "uniform", "in", "out", "inout", "layout", "std140",
        "binding", "location", "struct", "discard", "true", "false"
    };
    for (const QString &kw : keywords) {
        m_rules.push_back({ QRegularExpression(QStringLiteral(R"(\b%1\b)").arg(kw)), kwFmt });
    }

    // Types
    const QStringList types = {
        "void", "float", "int", "bool", "vec2", "vec3", "vec4",
        "ivec2", "ivec3", "ivec4", "mat2", "mat3", "mat4", "sampler2D"
    };
    for (const QString &t : types) {
        m_rules.push_back({ QRegularExpression(QStringLiteral(R"(\b%1\b)").arg(t)), typeFmt });
    }

    // Built-in GLSL + Sonora helper functions
    const QStringList funcs = {
        "sin", "cos", "tan", "asin", "acos", "atan", "pow", "exp", "log", "sqrt",
        "abs", "sign", "floor", "ceil", "fract", "mod", "min", "max", "clamp",
        "mix", "step", "smoothstep", "length", "distance", "dot", "cross",
        "normalize", "reflect", "texture", "specAt", "bandVal", "rot2",
        "hash21", "simplexNoise", "hsv2rgb", "rotate2D", "sdfCircle"
    };
    for (const QString &fn : funcs) {
        m_rules.push_back({ QRegularExpression(QStringLiteral(R"(\b%1\b(?=\s*\())").arg(fn)), builtinFmt });
    }

    // Sonora & Shadertoy uniforms
    m_rules.push_back({ QRegularExpression(QStringLiteral(
        R"(\b(uTime|uBeat|uBass|uMid|uTreble|uResolution|uAccent|uSecondary|uBgColor|uParams|uP[0-7]|uColor[0-3]|uTex[0-3]|uBands[0-7]|uMaskTex|uMaskInvert|qt_TexCoord0|qt_Opacity|qt_Matrix|fragColor|iTime|iResolution|iMouse|iChannel0)\b)")),
        uniformFmt });

    // Numbers & strings
    m_rules.push_back({ QRegularExpression(QStringLiteral(R"(\b\d+(\.\d+)?f?\b)")), numFmt });
    m_rules.push_back({ QRegularExpression(QStringLiteral(R"("[^"]*")")), stringFmt });

    // Comments (normal then @annotations highlighted brightly inside comments)
    m_rules.push_back({ QRegularExpression(QStringLiteral(R"(//[^\n]*)")), commentFmt });
    m_rules.push_back({ QRegularExpression(QStringLiteral(R"(@(param|group|range|label|color|enum|xy|default|texture|event|no-helpers)\b)")), annotFmt });
}

void GlslHighlighter::highlightBlock(const QString &text) {
    for (const Rule &r : m_rules) {
        auto it = r.pattern.globalMatch(text);
        while (it.hasNext()) {
            const auto m = it.next();
            setFormat(m.capturedStart(), m.capturedLength(), r.format);
        }
    }
}
