#version 440

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;

layout(location = 0) out vec3 vNormal;
layout(location = 1) out vec3 vWorldPos;

layout(std140, binding = 0) uniform buf {
    mat4 uMvp;
    mat4 uModel;
    vec4 uPrimary;
    vec4 uSecondary;
    vec4 uParams; // x=mode (0=holo, 1=solid, 2=wire, 3=points), y=opacity, z=time, w=audioEnergy
};

void main() {
    vec4 wp = uModel * vec4(aPos, 1.0);
    vWorldPos = wp.xyz;
    vNormal = normalize(mat3(uModel) * aNormal);
    gl_Position = uMvp * vec4(aPos, 1.0);
    gl_PointSize = 3.5 + uParams.w * 3.0;
}
