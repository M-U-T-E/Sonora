#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4  qt_Matrix;
    vec2  uResolution;
    float uTime;
    float uBeat;
    float uOpacity;
    float uMode;     // 0=vhs/crt, 1=scanlines, 2=vignette, 3=glow, 4=glitch, 5=rgb_fringe, 6=embers
    float uBass;
    float uPad;
};

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

void main() {
    vec2 uv = qt_TexCoord0;
    float op = clamp(uOpacity, 0.0, 1.0);
    vec3 col = vec3(0.0);
    float a = 0.0;

    if (uMode < 0.5) {
        // VHS / CRT / Tape noise / Tracking bar
        float scan = 0.5 + 0.5 * sin(uv.y * max(120.0, uResolution.y) * 1.15);
        float roll = exp(-abs(fract(uv.y + uTime * 0.11) - 0.5) * 28.0);
        float grain = hash12(floor(uv * vec2(320.0, 180.0)) + floor(uTime * 24.0)) - 0.5;
        vec2 edge = abs(uv - 0.5) * 2.0;
        float crtVig = smoothstep(0.65, 1.25, dot(edge, edge));
        col = vec3(0.95, 0.28, 0.55) * roll * 0.16 + vec3(0.02, 0.02, 0.04) * scan * 0.35 + vec3(grain * 0.22);
        a = clamp((scan * 0.18 + roll * 0.22 + abs(grain) * 0.24 + crtVig * 0.42) * op, 0.0, 0.72);
    } else if (uMode < 1.5) {
        // Crisp scanlines
        float scan = step(0.5, fract(uv.y * max(100.0, uResolution.y) * 0.5));
        col = vec3(0.0);
        a = scan * 0.26 * op;
    } else if (uMode < 2.5) {
        // Vignette
        float d = length((uv - 0.5) * vec2(1.18, 1.08));
        col = vec3(0.01, 0.015, 0.025);
        a = smoothstep(0.38, 0.92, d) * 0.65 * op;
    } else if (uMode < 3.5) {
        // HDR Glow pulse halo
        float d = length(uv - 0.5);
        col = mix(vec3(0.0, 0.85, 1.0), vec3(0.65, 0.25, 1.0), uv.x);
        a = exp(-d * 3.1) * (0.14 + uBeat * 0.18 + uBass * 0.10) * op;
    } else if (uMode < 4.5) {
        // Digital Glitch slice flash
        float band = floor(uv.y * 28.0);
        float n = hash12(vec2(band, floor(uTime * 14.0)));
        float sliceOn = step(0.90 - uBeat * 0.12, n);
        col = mix(vec3(0.0, 0.95, 1.0), vec3(1.0, 0.15, 0.55), hash12(vec2(band, 3.1)));
        a = sliceOn * (0.28 + uBeat * 0.24) * op;
    } else if (uMode < 5.5) {
        // Chromatic fringe edges
        float d = smoothstep(0.25, 0.85, length(uv - 0.5));
        col = mix(vec3(1.0, 0.1, 0.35), vec3(0.0, 0.9, 1.0), step(0.5, uv.x));
        a = d * (0.16 + uBeat * 0.14) * op;
    } else {
        // Starfield embers particle overlay
        for (int i = 0; i < 24; ++i) {
            float fi = float(i);
            float sx = fract(hash12(vec2(fi, 1.7)) + sin(uTime * 0.4 + fi) * 0.04);
            float sy = fract(hash12(vec2(fi, 4.3)) - uTime * (0.06 + fract(fi * 0.19) * 0.09 + uBass * 0.04));
            float dist = length((uv - vec2(sx, sy)) * vec2(uResolution.x / max(1.0, uResolution.y), 1.0));
            float sp = exp(-dist * 115.0) * (0.55 + uBeat * 0.6);
            col += mix(vec3(1.0, 0.65, 0.2), vec3(0.0, 0.95, 1.0), fract(fi * 0.37)) * sp;
            a += sp * 0.55;
        }
        a = clamp(a * op, 0.0, 0.95);
    }

    fragColor = vec4(col * a, a);
}
