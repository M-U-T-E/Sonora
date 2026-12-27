#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4  qt_Matrix;
    vec2  uResolution;
    float uIs3D;
    float uAlpha;
    float uPitch;
    float uYaw;
    float uPad0;
    float uPad1;
};

void main() {
    vec2 res = max(uResolution, vec2(1.0));
    vec2 px = qt_TexCoord0 * res;
    vec2 center = res * 0.5;
    float a = 0.0;
    vec3 col = vec3(0.45, 0.56, 0.76);

    // Subtle 2D studio grid + center axes + safe-frame crosshair
    if (uIs3D < 0.5) {
        vec2 gMinor = abs(fract((px - center) / 32.0 + 0.5) - 0.5) * 32.0;
        vec2 gMajor = abs(fract((px - center) / 128.0 + 0.5) - 0.5) * 128.0;
        float minorLine = 1.0 - smoothstep(0.0, 1.0, min(gMinor.x, gMinor.y));
        float majorLine = 1.0 - smoothstep(0.0, 1.1, min(gMajor.x, gMajor.y));
        float axisX = 1.0 - smoothstep(0.0, 1.2, abs(px.y - center.y));
        float axisY = 1.0 - smoothstep(0.0, 1.2, abs(px.x - center.x));

        a = max(minorLine * 0.055, majorLine * 0.11);
        if (axisX > 0.01) { col = mix(col, vec3(0.95, 0.30, 0.45), axisX); a = max(a, axisX * 0.24); }
        if (axisY > 0.01) { col = mix(col, vec3(0.20, 0.85, 0.55), axisY); a = max(a, axisY * 0.24); }

        // Title-safe 90% border guides
        vec2 dSafe = abs(qt_TexCoord0 - 0.5);
        float safeEdge = abs(max(dSafe.x, dSafe.y) - 0.45);
        float safeLine = 1.0 - smoothstep(0.0, 0.0018, safeEdge);
        a = max(a, safeLine * 0.12);
    } else {
        // Subtle 3D perspective horizon floor grid
        vec2 uv = (qt_TexCoord0 - 0.5) * vec2(res.x / res.y, 1.0);
        float horizon = clamp(0.06 + uPitch * 0.18, -0.22, 0.34);
        float dy = uv.y - horizon;
        if (dy > 0.002) {
            float z = 0.72 / dy;
            float x = uv.x * z + uYaw * 2.5;
            vec2 gv = abs(fract(vec2(x, z) * 0.65 - 0.5) - 0.5) / max(fwidth(vec2(x, z) * 0.65), vec2(0.001));
            float line = 1.0 - min(min(gv.x, gv.y), 1.0);
            float fade = exp(-z * 0.055) * smoothstep(0.002, 0.04, dy);
            a = line * fade * 0.28;
            float zAxis = (1.0 - smoothstep(0.0, 0.04, abs(fract(x * 0.0001) - 0.0))) * (1.0 - smoothstep(0.0, 0.05, abs(uv.x)));
            col = mix(col, vec3(0.0, 0.90, 1.0), zAxis * 0.6);
        }
    }

    float outA = clamp(a * uAlpha, 0.0, 1.0);
    fragColor = vec4(col * outA, outA);
}
