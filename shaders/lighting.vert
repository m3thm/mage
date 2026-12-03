#version 330 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;

out vec3 fragPos;
out vec3 normal;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;

uniform mat3 uNormalMatrix;

void main()
{
    // Calculate the vertex position in world space.
    vec4 worldPos = uModel * vec4(aPos, 1.0);

    fragPos = worldPos.xyz;

    // Transform the local normal into world space.
    normal = uNormalMatrix * aNormal;

    // Transform the vertex into clip space.
    gl_Position = uProjection * uView * worldPos;
}
