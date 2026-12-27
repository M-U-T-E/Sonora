#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4  qt_Matrix;
    float qt_Opacity;
    float uInvert;
    float uRubylith; // 1.0 while painting -> semi-transparent magenta/red overlay
};

layout(binding = 1) uniform sampler2D uMaskTex;

void main() {
    float m = texture(uMaskTex, qt_TexCoord0).r;
    if (uInvert > 0.5) m = 1.0 - m;
    float blocked = clamp(1.0 - m, 0.0, 1.0);
    if (uRubylith > 0.5) {
        // Wallpaper Engine style rubylith highlight over masked-out areas while painting
        vec3 col = vec3(1.0, 0.12, 0.36);
        float a = blocked * 0.48 * qt_Opacity;
        fragColor = vec4(col * a, a);
    } else {
        // Darken masked-out regions to zero so the mask cleanly clips the stage output
        vec3 col = vec3(0.02, 0.025, 0.04);
        float a = blocked * qt_Opacity;
        fragColor = vec4(col * a, a);
    }
}
