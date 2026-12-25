#version 330 core

const int MaxLights = 8;
const int DirectionalKind = 0;
const int PointKind = 1;
const int SpotKind = 2;

struct LightRecord {
    vec4 position;
    vec4 rayDirection;
    vec4 radiance;
    ivec4 typeAndReserved;

    vec4 falloff;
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

    if (!(squaredMagnitude > 0.0) || isinf(squaredMagnitude)) {
        return vec3(0.0);
    }

    return value * inversesqrt(squaredMagnitude);
}

vec3 surfaceResponse(vec3 towardSource, vec3 normal, vec3 observer, vec3 baseColor) {
    float facing = clamp(dot(normal, towardSource), 0.0, 1.0);

    if (facing <= 0.0) { 
        return vec3(0.0); 
    }

    vec3 reflected = 2.0 * facing * normal - towardSource;

    float alignment = clamp(dot(reflected, observer), 0.0, 1.0);

    float highlight = material.surface.x * pow(alignment, material.surface.y);

    return baseColor * facing + vec3(highlight);
}

vec3 evaluateLight(LightRecord source, vec3 point, vec3 normal, vec3 observer, vec3 baseColor) {
    int kind = source.typeAndReserved.x;

    vec3 towardSource;
    float weight = 1.0;

    if (kind == DirectionalKind) {
        towardSource = -source.rayDirection.xyz;
    }
    else if (kind == PointKind || kind == SpotKind) {
        vec3 displacement = source.position.xyz - point;

        float distanceSquared = dot(displacement, displacement);

        if (!(distanceSquared > 0.0) || isinf(distanceSquared)) {
            return vec3(0.0);
        }

        float distanceToSource = sqrt(distanceSquared);

        towardSource = displacement / distanceToSource;

        float relativeDistance = distanceToSource / source.falloff.x;

        weight = 1.0 / (1.0 + relativeDistance * relativeDistance);

        if (kind == SpotKind) {
            float coneAlignment = dot(source.rayDirection.xyz, -towardSource);
            float coneWeight = smoothstep(source.falloff.z, source.falloff.y, coneAlignment);
            weight *= coneWeight;
        }
    }
    else {
        return vec3(0.0);
    }

    if (weight <= 0.0) {
        return vec3(0.0);
    }

    return source.radiance.rgb * weight * surfaceResponse(towardSource, normal, observer, baseColor);
}

void main() {
    vec4 sampledColor = texture(uBaseColorMap, surfaceUV);

    vec3 baseColor = sampledColor.rgb * material.baseColor.rgb;
    float alpha = sampledColor.a * material.baseColor.a;

    vec3 normal = unitVector(surfaceNormal);

    vec3 observer = unitVector(frame.eyeAndTime.xyz - surfacePosition);

    vec3 appearance = baseColor * lighting.ambient.rgb + material.emissive.rgb;

    int count = clamp(lighting.countAndReserved.x, 0, MaxLights);

    for (int i = 0; i < count; ++i) {
        LightRecord source = lighting.lights[i];
        appearance += evaluateLight(source, surfacePosition, normal, observer, baseColor);
    }

        fragmentColor = vec4(appearance, alpha);
}