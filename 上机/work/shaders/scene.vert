#version 330 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aUV;
layout (location = 3) in vec4 aAttrib; // x: materialId, y: ao, z: dampness, w: extra

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;
out float vMatId;
out float vAO;
out float vDamp;
out float vExtra;

void main()
{
    vec4 worldPos = uModel * vec4(aPos, 1.0);
    vWorldPos = worldPos.xyz;
    vNormal   = normalize(mat3(uModel) * aNormal);
    vUV       = aUV;
    vMatId    = aAttrib.x;
    vAO       = aAttrib.y;
    vDamp     = aAttrib.z;
    vExtra    = aAttrib.w;

    gl_Position = uProjection * uView * worldPos;
}
