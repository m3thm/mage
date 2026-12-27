#version 330 core

layout(location = 0) in vec3 vertexPosition;
layout(location = 1) in vec3 vertexNormal;
layout(location = 2) in vec2 vertexTexCoord;
#ifdef HAS_NORMAL_MAP
layout(location = 3) in vec4 vertexTangent;
#endif

layout(std140) uniform FrameData {
    mat4 view;
    mat4 projection;
    mat4 viewProjection;
    vec4 eyeAndTime;
    vec4 clipAndExposure;
} frame;

uniform mat4 uModel;

out vec3 surfacePosition;
out vec3 objectNormal;
#ifdef HAS_NORMAL_MAP
out vec4 objectTangent;
#endif
out vec2 surfaceUV;

void main() {
    vec4 worldPoint = uModel * vec4(vertexPosition, 1.0);

    surfacePosition = worldPoint.xyz;
    objectNormal = vertexNormal;
#ifdef HAS_NORMAL_MAP
    objectTangent = vertexTangent;
#endif
    surfaceUV = vertexTexCoord;

    gl_Position = frame.viewProjection * worldPoint;
}