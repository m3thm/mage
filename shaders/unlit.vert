#version 330 core

layout(location = 0) in vec3 vertexPosition;
layout(location = 2) in vec2 vertexTexCoord;

layout(std140) uniform FrameData {
    mat4 view;
    mat4 projection;
    mat4 viewProjection;
    vec4 eyeAndTime;
    vec4 clipAndExposure;
} frame;

uniform mat4 uModel;

out vec2 surfaceUV;

void main() {
    vec4 worldPosition = uModel * vec4(vertexPosition, 1.0);

    gl_Position = frame.viewProjection * worldPosition;

    surfaceUV = vertexTexCoord;
}