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
    vec4  uParams; // x=ripple, y=spin, z=glow, w=zoom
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

float mapOrb(vec3 p) {
    float spin = uTime * uParams.y;
    p.xz = rot2(spin * 0.65) * p.xz;
    p.yz = rot2(spin * 0.35 + sin(uTime * 0.4) * 0.25) * p.yz;

    float lat = clamp(abs(p.y) / max(0.001, length(p)), 0.0, 1.0);
    float band = specAt(lat);

    float ripple = uParams.x;
    float w1 = sin(p.x * 5.0 + uTime * 2.1) * cos(p.y * 5.0 - uTime * 1.7) * sin(p.z * 5.0 + uTime * 1.3);
    float w2 = sin(p.x * 10.0 - uTime * 3.0 + p.y * 6.0) * 0.35 * (0.2 + uTreble);
    float disp = (w1 * (0.08 + uBass * 0.22 + band * 0.14) + w2 * (0.05 + uMid * 0.12)) * ripple;

    float r = 0.88 + uBeat * 0.12 + band * 0.06;
    return (length(p) - r - disp) * 0.68;
}

vec3 calcNormal(vec3 p) {
    vec2 e = vec2(0.003, -0.003);
    return normalize(
        e.xyy * mapOrb(p + e.xyy) +
        e.yyx * mapOrb(p + e.yyx) +
        e.yxy * mapOrb(p + e.yxy) +
        e.xxx * mapOrb(p + e.xxx)
    );
}

void main() {
    float glowAmt = uParams.z;
    float zoom = clamp(uParams.w, 1.8, 5.2);

    vec2 uv = (qt_TexCoord0 - 0.5) * vec2(uResolution.x / max(1.0, uResolution.y), -1.0);
    vec3 acc = uAccent.rgb;
    vec3 sec = uSecondary.rgb;
    vec3 bg = uBgColor.rgb;

    vec3 ro = vec3(0.0, 0.0, zoom);
    vec3 rd = normalize(vec3(uv, -1.6));

    // Ambient backdrop halo behind the 3D orb
    float bgRad = length(uv);
    vec3 col = bg * 0.85
             + mix(acc, sec, 0.5 + 0.5 * sin(uTime * 0.4 + uv.x)) * exp(-bgRad * 2.1) * (0.22 + uBass * 0.32) * glowAmt;

    // Subtle orbiting audio halo ring
    float ringSpec = specAt(abs(atan(uv.y, uv.x) / 3.14159265));
    float ringR = (0.40 + uBeat * 0.03 + ringSpec * 0.05) * (3.0 / zoom);
    col += mix(sec, acc, ringSpec) * exp(-abs(bgRad - ringR) * 38.0) * (0.28 + ringSpec * 0.65) * glowAmt;

    float t = 0.0;
    float hit = 0.0;
    float closest = 10.0;
    for (int i = 0; i < 52; ++i) {
        vec3 p = ro + rd * t;
        float d = mapOrb(p);
        closest = min(closest, d);
        if (d < 0.0025) {
            hit = 1.0;
            break;
        }
        t += d;
        if (t > 8.5) break;
    }

    if (hit > 0.5) {
        vec3 p = ro + rd * t;
        vec3 n = calcNormal(p);
        vec3 v = -rd;
        float fres = pow(clamp(1.0 - max(dot(n, v), 0.0), 0.0, 1.0), 2.6);

        // Iridescent metallic shading driven by normal + audio energy
        float irid = 0.5 + 0.5 * sin(dot(n, vec3(2.2, 3.1, 1.7)) * 2.4 + uTime * 0.9);
        vec3 baseCol = mix(acc, sec, irid);
        vec3 l1 = normalize(vec3(1.8, 2.4, 2.2));
        vec3 l2 = normalize(vec3(-2.1, -1.2, 1.6));
        float spec1 = pow(max(dot(reflect(-l1, n), v), 0.0), 28.0);
        float spec2 = pow(max(dot(reflect(-l2, n), v), 0.0), 16.0);
        float diff1 = max(dot(n, l1), 0.0);

        vec3 orbCol = bg * 0.28
                    + baseCol * (0.22 + diff1 * 0.55)
                    + mix(acc, sec, 0.55) * fres * (1.25 + uBeat * 0.8) * glowAmt
                    + vec3(1.0) * spec1 * (0.75 + uTreble * 0.5)
                    + sec * spec2 * 0.6;
        col = orbCol;
    } else {
        // Soft atmospheric corona wrapping the orb silhouette
        float corona = exp(-closest * 9.0) * (0.55 + uBeat * 0.65) * glowAmt;
        col += mix(acc, sec, 0.5 + 0.5 * sin(uv.y * 3.0 + uTime)) * corona * 0.65;
    }

    col = col / (col + vec3(1.0)) * 1.24;
    fragColor = vec4(col * qt_Opacity, qt_Opacity);
}
