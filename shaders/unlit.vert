#version 330 core

layout(location = 0) in vec3 vertexPosition;
layout(location = 2) in vec2 vertexTexCoord;

#include "frame.glsl"

uniform mat4 uModel;

out vec2 surfaceUV;
out vec3 surfacePosition;

void main() {
    vec4 worldPosition = uModel * vec4(vertexPosition, 1.0);

    gl_Position = frame.viewProjection * worldPosition;

    surfaceUV = vertexTexCoord;
    surfacePosition = worldPosition.xyz;
}