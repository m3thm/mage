layout(std140) uniform FrameData {
    mat4 view;
    mat4 projection;
    mat4 viewProjection;
    vec4 eyeAndTime;
    vec4 clipAndExposure;
    vec4 fogColorDensity;
    vec4 fogParams;
} frame;
