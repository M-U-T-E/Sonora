#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4  qt_Matrix;
    float uOpacity;
    float uPad0;
    float uPad1;
    float uPad2;
};

layout(binding = 1) uniform sampler2D uImg;

void main() {
    vec4 c = texture(uImg, qt_TexCoord0);
    float a = c.a * clamp(uOpacity, 0.0, 1.0);
    fragColor = vec4(c.rgb * a, a);
}
