#version 330 core

const int MaxLights = 8;
const int DirectionalKind = 0;

struct LightRecord {
    vec4 position;
    vec4 rayDirection;
    vec4 radiance;
    ivec4 typeAndReserved;
};

layout(std140) uniform FrameData {
    mat4 view;
    mat4 projection;
    mat4 viewProjection;
    vec4 eyeAndTime;
    vec4 clipAndExposure;
} frame;

layout(std140) uniform LightData {
    ivec4 countAndReserved;
    vec4 ambient;
    LightRecord lights[MaxLights];
    mat4 shadowViewProjection;
} lighting;

layout(std140) uniform MaterialData {
    vec4 baseColor;
    vec4 emissive;
    vec4 surface;
} material;

uniform sampler2D uBaseColorMap;

in vec3 surfacePosition;
in vec3 surfaceNormal;
in vec2 surfaceUV;

out vec4 fragmentColor;

vec3 unitVector(vec3 value) {
    float squaredMagnitude = dot(value, value);

    if (squaredMagnitude <= 0.0) {
        return vec3(0.0);
    }

    return value * inversesqrt(squaredMagnitude);
}

vec3 evaluateDirectional(LightRecord source, vec3 normal, vec3 observer, vec3 baseColor) {
    vec3 towardSource = -source.rayDirection.xyz;

    float facing = dot(normal, towardSource);

    if (facing <= 0.0) {
        return vec3(0.0);
    }

    vec3 reflected = 2.0 * facing * normal - towardSource;

    float alignment = max(dot(reflected, observer), 0.0);

    float highlight = material.surface.x * pow(alignment, material.surface.y);

    vec3 diffuseResponse = baseColor * facing;
    vec3 specularResponse = vec3(highlight);

    return source.radiance.rgb * (diffuseResponse + specularResponse);
}

void main() {
    vec3 baseColor = texture(uBaseColorMap, surfaceUV).rgb * material.baseColor.rgb;

    vec3 normal = unitVector(surfaceNormal);

    vec3 observer = unitVector(frame.eyeAndTime.xyz - surfacePosition);

    vec3 appearance = baseColor * lighting.ambient.rgb + material.emissive.rgb;

    int count = clamp(lighting.countAndReserved.x, 0, MaxLights);

    for (int i = 0; i < count; ++i) {
        LightRecord source = lighting.lights[i];

        if (source.typeAndReserved.x == DirectionalKind) {
            appearance += evaluateDirectional(source, normal, observer, baseColor);
        }
    }

    fragmentColor = vec4(appearance, 1.0);
}