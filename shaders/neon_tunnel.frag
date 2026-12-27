#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4  qt_Matrix;
    float qt_Opacity;
    float uTime;
    float uBeat;
    float uBass;
    float uMid;
    float uTreble;
    vec2  uResolution;
    vec4  uAccent;
    vec4  uSecondary;
    vec4  uBgColor;
    vec4  uParams; // x=speed, y=twist, z=glow, w=shape(0=round, 1=square)
    vec4  uBands0;
    vec4  uBands1;
    vec4  uBands2;
    vec4  uBands3;
    vec4  uBands4;
    vec4  uBands5;
    vec4  uBands6;
    vec4  uBands7;
};

float bandVal(int i) {
    if (i < 4) {
        if (i == 0) return uBands0.x;
        if (i == 1) return uBands0.y;
        if (i == 2) return uBands0.z;
        return uBands0.w;
    } else if (i < 8) {
        if (i == 4) return uBands1.x;
        if (i == 5) return uBands1.y;
        if (i == 6) return uBands1.z;
        return uBands1.w;
    } else if (i < 12) {
        if (i == 8) return uBands2.x;
        if (i == 9) return uBands2.y;
        if (i == 10) return uBands2.z;
        return uBands2.w;
    } else if (i < 16) {
        if (i == 12) return uBands3.x;
        if (i == 13) return uBands3.y;
        if (i == 14) return uBands3.z;
        return uBands3.w;
    } else if (i < 20) {
        if (i == 16) return uBands4.x;
        if (i == 17) return uBands4.y;
        if (i == 18) return uBands4.z;
        return uBands4.w;
    } else if (i < 24) {
        if (i == 20) return uBands5.x;
        if (i == 21) return uBands5.y;
        if (i == 22) return uBands5.z;
        return uBands5.w;
    } else if (i < 28) {
        if (i == 24) return uBands6.x;
        if (i == 25) return uBands6.y;
        if (i == 26) return uBands6.z;
        return uBands6.w;
    }
    if (i == 28) return uBands7.x;
    if (i == 29) return uBands7.y;
    if (i == 30) return uBands7.z;
    return uBands7.w;
}

float specAt(float u) {
    float x = clamp(u, 0.0, 1.0) * 31.0;
    int i0 = int(floor(x));
    int i1 = min(31, i0 + 1);
    return mix(bandVal(i0), bandVal(i1), fract(x));
}

mat2 rot2(float a) {
    float c = cos(a);
    float s = sin(a);
    return mat2(c, -s, s, c);
}

void main() {
    float speed = uParams.x;
    float twist = uParams.y;
    float glowAmt = uParams.z;
    float shapeMix = clamp(uParams.w, 0.0, 1.0);

    vec2 uv = (qt_TexCoord0 - 0.5) * vec2(uResolution.x / max(1.0, uResolution.y), -1.0);
    float t = uTime * speed;

    vec3 acc = uAccent.rgb;
    vec3 sec = uSecondary.rgb;
    vec3 bg = uBgColor.rgb;
    vec3 col = bg * 0.65;

    // Slight beat-reactive camera bob and FOV punch
    vec3 ro = vec3(sin(t * 0.45) * 0.18, cos(t * 0.37) * 0.14, t * 2.4);
    float fov = 1.25 - uBeat * 0.14;
    vec3 rd = normalize(vec3(uv, fov));

    float dist = 0.0;
    float accumGlow = 0.0;
    vec3 tint = vec3(0.0);

    for (int i = 0; i < 48; ++i) {
        vec3 p = ro + rd * dist;
        float tw = p.z * twist * 0.18 + sin(t * 0.3) * 0.25 * uMid;
        vec2 q = rot2(tw) * p.xy;

        // Morph smoothly between circular and square sci-fi corridor
        float rCircle = length(q);
        float rSquare = max(abs(q.x), abs(q.y)) * 1.12;
        float r = mix(rCircle, rSquare, shapeMix);

        float ang = atan(q.y, q.x) / 6.2831853 + 0.5;
        float band = specAt(abs(ang * 2.0 - 1.0));
        float tunnelR = 1.25 + uBass * 0.22 - band * 0.26;
        float wallD = tunnelR - r;

        // Glowing periodic rings rushing past the camera
        float zCell = fract(p.z * 0.55) - 0.5;
        float ringD = max(abs(wallD), abs(zCell) * 1.35);

        // Longitudinal laser rails
        float rail = abs(fract(ang * 8.0) - 0.5);
        float railGlow = exp(-rail * 26.0) * exp(-abs(wallD) * 6.5) * (0.35 + band * 1.2);

        float stepD = max(0.028, abs(wallD) * 0.55 + 0.015);
        float depthFade = exp(-dist * 0.11);

        float ringGlow = exp(-ringD * 10.5) * (0.65 + uBeat * 0.9 + band * 0.85);
        float wallGlow = exp(-abs(wallD) * 7.5) * (0.12 + band * 0.35);
        float g = (ringGlow + railGlow * 0.85 + wallGlow) * depthFade * 0.085 * glowAmt;

        float colorMix = 0.5 + 0.5 * sin(p.z * 0.38 - t * 0.6 + ang * 6.2831853);
        vec3 stepCol = mix(acc, sec, colorMix);
        stepCol = mix(stepCol, vec3(1.0), clamp(band * 0.35 + uBeat * 0.25, 0.0, 0.65));

        tint += stepCol * g;
        accumGlow += g;
        dist += stepD;
        if (dist > 18.0) break;
    }

    // Bright vanishing core pulsing with the kick drum
    float core = exp(-length(uv) * (4.2 - uBeat * 1.1)) * (0.35 + uBass * 0.85) * glowAmt;
    col += tint + mix(sec, vec3(1.0), 0.55) * core;

    // Gentle vignette & soft tone mapping
    float vig = 1.0 - smoothstep(0.45, 1.28, length(uv));
    col = col * (0.55 + 0.45 * vig);
    col = col / (col + vec3(1.0)) * 1.28;

    fragColor = vec4(col * qt_Opacity, qt_Opacity);
}
