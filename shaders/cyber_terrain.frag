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
    vec4  uParams; // x=speed, y=height, z=gridGlow, w=sunSize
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

float terrainH(vec2 p) {
    float valley = smoothstep(0.55, 4.8, abs(p.x));
    float specU = clamp(abs(p.x) / 9.0, 0.0, 1.0);
    float band = specAt(specU);
    float ridge = sin(p.x * 0.65) * cos(p.y * 0.42) * 0.6
                + sin(p.x * 1.45 - p.y * 0.85) * 0.35
                + cos(p.y * 1.6) * 0.18;
    float h = max(0.0, ridge + 0.55) * valley * uParams.y * (0.65 + band * 1.35 + uBass * 0.35);
    return h;
}

void main() {
    float speed = uParams.x;
    float gridGlow = uParams.z;
    float sunSize = uParams.w;

    vec2 uv = (qt_TexCoord0 - 0.5) * vec2(uResolution.x / max(1.0, uResolution.y), -1.0);
    vec3 acc = uAccent.rgb;
    vec3 sec = uSecondary.rgb;
    vec3 bg = uBgColor.rgb;

    // Sky gradient + glowing retro striped sun
    float skyT = clamp(uv.y * 1.45 + 0.25, 0.0, 1.0);
    vec3 skyCol = mix(mix(bg, acc, 0.28 + uBeat * 0.12), bg * 0.55, skyT);

    vec2 sunPos = vec2(0.0, 0.11);
    float sunDist = length(uv - sunPos);
    float sunR = sunSize * (1.0 + uBeat * 0.06);
    float sunHalo = exp(-sunDist * 3.8) * (0.45 + uBass * 0.45);
    skyCol += mix(acc, sec, 0.4) * sunHalo;

    if (sunDist < sunR) {
        float sy = clamp((uv.y - (sunPos.y - sunR)) / max(0.001, 2.0 * sunR), 0.0, 1.0);
        // Classic static synthwave sun: solid upper dome, progressively wider cuts below.
        float yCut = clamp((0.52 - sy) / 0.52, 0.0, 1.0);
        float gap = mix(0.07, 0.23, yCut);
        float bandPhase = fract(yCut * 5.0);
        float cut = (sy < 0.52 && yCut > 0.10)
            ? smoothstep(gap - 0.035, gap + 0.035, abs(bandPhase - 0.5))
            : 1.0;
        vec3 sunBot = mix(sec, acc, 0.35) * 1.15;
        vec3 sunTop = mix(acc, vec3(1.0, 0.90, 0.68), 0.58) * 1.25;
        vec3 sunCol = mix(sunBot, sunTop, pow(sy, 0.85));
        skyCol = mix(skyCol, sunCol, cut * smoothstep(sunR, sunR - 0.004, sunDist));
    }

    // Horizon laser bloom
    skyCol += mix(acc, sec, 0.55) * exp(-abs(uv.y + 0.02) * 26.0) * (0.45 + uBass * 0.55);

    vec3 col = skyCol;

    // Raymarch the audio-reactive synthwave canyon without tunneling or sky holes.
    float camX = sin(uTime * 0.25) * 0.45;
    float camZ = uTime * speed * 3.2;
    float camY = max(1.42 + uBass * 0.12, terrainH(vec2(camX, camZ)) + 0.45);
    vec3 ro = vec3(camX, camY, camZ);
    vec3 rd = normalize(vec3(uv.x, uv.y - 0.10, 1.35));

    // Monotonic geometric heightfield march: never stalls in the valley floor,
    // so distant mountain bases can never vanish under floating peaks.
    if (rd.y < 0.42) {
        float t = 0.15;
        float prevT = t;
        float hit = 0.0;
        vec3 hp = ro;
        for (int i = 0; i < 128; ++i) {
            vec3 p = ro + rd * t;
            float d = p.y - terrainH(p.xz);
            if (d <= 0.0) {
                float tLo = prevT;
                float tHi = t;
                // 6-step bisection snaps hit onto the exact terrain surface.
                for (int b = 0; b < 6; ++b) {
                    float tMid = 0.5 * (tLo + tHi);
                    vec3 pm = ro + rd * tMid;
                    if (pm.y - terrainH(pm.xz) > 0.0) tLo = tMid;
                    else tHi = tMid;
                }
                t = 0.5 * (tLo + tHi);
                hp = ro + rd * t;
                hit = 1.0;
                break;
            }
            prevT = t;
            t += 0.08 + t * 0.020;
            if (t > 42.0) break;
        }
        // Guarantee downward rays never expose sky holes beyond max march distance.
        if (hit < 0.5 && rd.y < -0.002) {
            float tg = -ro.y / rd.y;
            if (tg > 0.0 && tg < 60.0) {
                t = tg;
                hp = ro + rd * t;
                hit = 1.0;
            }
        }
        if (hit > 0.5) {
            float e = 0.08;
            float hx = terrainH(hp.xz + vec2(e, 0.0)) - terrainH(hp.xz - vec2(e, 0.0));
            float hz = terrainH(hp.xz + vec2(0.0, e)) - terrainH(hp.xz - vec2(0.0, e));
            vec3 n = normalize(vec3(-hx, 2.0 * e, -hz));
            float rim = pow(clamp(1.0 - max(dot(n, -rd), 0.0), 0.0, 1.0), 2.5);

            vec2 g = abs(fract(hp.xz * 0.95 - 0.5) - 0.5);
            float line = min(g.x, g.y);
            float grid = exp(-line * 20.0) * gridGlow;
            float elev = clamp(hp.y * 0.55, 0.0, 1.0);
            vec3 lineCol = mix(sec, acc, elev);
            vec3 ground = bg * 0.14 + mix(bg * 0.22, acc * 0.26, elev) * rim
                        + lineCol * grid * (0.55 + uMid * 0.75 + uBeat * 0.45);
            float fog = 1.0 - exp(-t * 0.044);
            col = mix(ground, skyCol, clamp(fog * smoothstep(18.0, 42.0, t), 0.0, 0.78));
        }
    }

    col = col / (col + vec3(1.0)) * 1.25;
    fragColor = vec4(col * qt_Opacity, qt_Opacity);
}
