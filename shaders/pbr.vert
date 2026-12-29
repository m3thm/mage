#version 330 core

#ifdef MAGE_SKIN

layout(location=4) in uvec4 jointIds;
layout(location=5) in vec4 weights;
layout(std140) uniform JointData { mat4 joints[128]; };
mat4 skinMatrix() {
    return weights.x*joints[jointIds.x] + weights.y*joints[jointIds.y]
         + weights.z*joints[jointIds.z] + weights.w*joints[jointIds.w];
}
#endif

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
    vec4 point=vec4(vertexPosition,1.0);
    objectNormal=vertexNormal;
#ifdef HAS_NORMAL_MAP
    objectTangent=vertexTangent;
#endif
#ifdef MAGE_SKIN
    mat4 skin=skinMatrix();
    point=vec4((skin*point).xyz,1.0);
    mat3 linear=mat3(skin);
    float det=determinant(linear);
    if (abs(det)>1e-8) {
        objectNormal=transpose(inverse(linear))*vertexNormal;
#ifdef HAS_NORMAL_MAP
        objectTangent=vec4(linear*vertexTangent.xyz,vertexTangent.w*sign(det));
#endif
    }
#endif
    vec4 worldPoint=uModel*point;
    surfacePosition=worldPoint.xyz;
    surfaceUV = vertexTexCoord;

    gl_Position = frame.viewProjection * worldPoint;
}