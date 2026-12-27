#version 440

layout(location = 0) in vec3 vNormal;
layout(location = 1) in vec3 vWorldPos;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 uMvp;
    mat4 uModel;
    vec4 uPrimary;
    vec4 uSecondary;
    vec4 uParams; // x=mode (0=holo, 1=solid, 2=wire, 3=points), y=opacity, z=time, w=audioEnergy
};

void main() {
    float mode = uParams.x;
    float opacity = clamp(uParams.y, 0.0, 1.0);
    float t = uParams.z;
    float energy = clamp(uParams.w, 0.0, 1.0);

    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) n = -n;
    vec3 v = normalize(vec3(0.0, 0.25, 3.2) - vWorldPos);
    vec3 l1 = normalize(vec3(0.6, 0.85, 0.7));
    vec3 l2 = normalize(vec3(-0.7, -0.2, 0.5));

    float diff1 = max(dot(n, l1), 0.0);
    float diff2 = max(dot(n, l2), 0.0);
    float fresnel = pow(1.0 - max(dot(n, v), 0.0), 2.3);
    vec3 h = normalize(l1 + v);
    float spec = pow(max(dot(n, h), 0.0), 28.0);

    vec3 col;
    float a = opacity;
    if (mode < 0.5) {
        // Hologram: Fresnel rim + subtle scanlines + audio pulse
        float scan = 0.78 + 0.22 * sin(vWorldPos.y * 28.0 - t * 4.5);
        col = mix(uPrimary.rgb * 0.28, uSecondary.rgb * 1.25, fresnel);
        col += uPrimary.rgb * (diff1 * 0.45 + spec * 0.55 + energy * 0.25);
        col *= scan;
        a = opacity * clamp(0.28 + fresnel * 0.78 + spec * 0.3, 0.0, 1.0);
    } else if (mode < 1.5) {
        // Solid lit metallic studio shading
        vec3 base = mix(uPrimary.rgb, uSecondary.rgb, clamp(vWorldPos.y * 0.45 + 0.5, 0.0, 1.0) * 0.35);
        col = base * (0.16 + diff1 * 0.75 + diff2 * 0.24) + mix(vec3(1.0), uSecondary.rgb, 0.4) * spec * 0.75;
        col += uPrimary.rgb * fresnel * (0.28 + energy * 0.35);
    } else if (mode < 2.5) {
        // Wireframe
        col = mix(uPrimary.rgb, uSecondary.rgb, clamp(vWorldPos.y * 0.5 + 0.5, 0.0, 1.0));
        col *= (1.0 + energy * 0.65);
        a = opacity * 0.92;
    } else {
        // Points
        col = mix(uPrimary.rgb, uSecondary.rgb, 0.5 + 0.5 * sin(vWorldPos.y * 4.0 + t * 2.0));
        col *= (1.15 + energy * 0.7);
    }
    fragColor = vec4(col * a, a);
}
