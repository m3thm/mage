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
    vec4 shadowParameters;
} lighting;

#include "material.glsl"
uniform sampler2D uMetallicRoughnessMap;
uniform sampler2D uOcclusionMap;
uniform sampler2D uShadowMap;
uniform samplerCube uIrradianceMap;
uniform samplerCube uPrefilterMap;
uniform sampler2D uBrdfLut;

in vec3 surfacePosition;
uniform mat3 uNormalMatrix;
#ifdef HAS_NORMAL_MAP
uniform sampler2D uNormalMap;
uniform float uNormalScale;
#endif

in vec3 objectNormal;
#ifdef HAS_NORMAL_MAP
in vec4 objectTangent;
#endif
in vec2 surfaceUV;

out vec4 fragmentColor;

vec3 unitVector(vec3 value) {
    float squaredMagnitude = dot(value, value);

    if (!(squaredMagnitude > 0.0) || isinf(squaredMagnitude)) {
        return vec3(0.0);
    }

    return value * inversesqrt(squaredMagnitude);
}

const float PI = 3.14159265359;

float distributionGGX(float nh, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float d = (1.0 - nh * nh) + nh * nh * a2;
    return a2 / (PI * d * d);
}

float geometryDirect(float nx, float roughness) {
    float r = roughness + 1.0;
    float k = r * r / 8.0;
    return nx / (nx * (1.0 - k) + k);
}

vec3 fresnelSchlick(float vh, vec3 f0) {
    return f0 + (1.0 - f0) * pow(1.0 - vh, 5.0);
}

vec3 surfaceResponse(vec3 L, vec3 N, vec3 V, vec3 baseColor, vec2 mr) {
    float nl = clamp(dot(N, L), 0.0, 1.0);
    float nv = clamp(dot(N, V), 0.0, 1.0);
    if (nl <= 0.0 || nv <= 0.0) return vec3(0.0);

    vec3 H = unitVector(V + L);
    float nh = clamp(dot(N, H), 0.0, 1.0);
    float vh = clamp(dot(V, H), 0.0, 1.0);
    vec3 F = fresnelSchlick(vh, mix(vec3(0.04), baseColor, mr.x));
    float D = distributionGGX(nh, mr.y);
    float G = geometryDirect(nv, mr.y) * geometryDirect(nl, mr.y);
    vec3 specular = D * G * F / max(4.0 * nv * nl, 1e-6);
    vec3 diffuse = (1.0 - F) * (1.0 - mr.x) * baseColor / PI;
    return (diffuse + specular) * nl;
}

float shadowVisibility(vec3 position, vec3 normal, vec3 towardLight) {
    vec4 receiver = lighting.shadowViewProjection * vec4(position, 1.0);
    if (any(greaterThan(abs(receiver.xyz), vec3(receiver.w)))) return 1.0;
    float normalBias = lighting.shadowParameters.y;

    vec4 lightSpace = lighting.shadowViewProjection * vec4(position + normal * normalBias, 1.0);
    vec3 coordinates = (lightSpace.xyz / lightSpace.w) * 0.5 + 0.5;

    if (coordinates.x < 0.0 || coordinates.x > 1.0 ||
        coordinates.y < 0.0 || coordinates.y > 1.0 ||
        coordinates.z < 0.0 || coordinates.z > 1.0) {
        return 1.0;
    }

    float facing = clamp(dot(normal, towardLight), 0.0, 1.0);
    float configuredDepthBias = lighting.shadowParameters.x;
    float depthBias = max(configuredDepthBias * (1.0 - facing), configuredDepthBias * 0.25);
    float comparisonDepth = coordinates.z - depthBias;

    vec2 texelSize = 1.0 / vec2(textureSize(uShadowMap, 0));
    float visibility = 0.0;

    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            vec2 uv = coordinates.xy + vec2(float(x), float(y)) * texelSize;
            if (any(lessThan(uv, vec2(0.0))) || any(greaterThanEqual(uv, vec2(1.0)))) {
                visibility += 1.0;
                continue;
            }
            float nearestDepth = texture(uShadowMap, uv).r;

            visibility += comparisonDepth <= nearestDepth ? 1.0 : 0.0;
        }
    }

    return visibility / 9.0;
}

vec3 evaluateLight(LightRecord source, vec3 point, vec3 normal, vec3 observer, vec3 baseColor, vec2 mr) {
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

    return source.radiance.rgb * weight * surfaceResponse(towardSource, normal, observer, baseColor, mr);
}

vec3 shadingNormal() {
    vec3 n = unitVector(objectNormal);
#ifdef HAS_NORMAL_MAP
    // The scale test is uniform across the draw, preserving mip derivatives.
    if (uNormalScale != 0.0) {
        vec3 sampleN = texture(uNormalMap, surfaceUV).xyz * 2.0 - 1.0;
        sampleN.xy *= uNormalScale;
        vec3 t = unitVector(objectTangent.xyz - n * dot(n, objectTangent.xyz));
        if (abs(objectTangent.w) > 0.5 && dot(t, t) > 0.0) {
            vec3 b = sign(objectTangent.w) * cross(n, t);
            vec3 mapped = unitVector(mat3(t, b, n) * sampleN);
            if (dot(mapped, mapped) > 0.0) {
                n = mapped;
            }
        }
    }
#endif
    // Transform the complete perturbed normal once. Inverse transpose
    // includes reflections and non-uniform scale, so do not flip TBN twice.
    vec3 worldN = unitVector(uNormalMatrix * n);
    return gl_FrontFacing ? worldN : -worldN;
}

void main() {
    vec4 sampledColor = texture(uBaseColorMap, surfaceUV);

    vec3 baseColor = sampledColor.rgb * material.baseColor.rgb;
    float alpha = sampledColor.a * material.baseColor.a;

    vec3 normal = shadingNormal();

    vec3 observer = unitVector(frame.eyeAndTime.xyz - surfacePosition);

    // Linear glTF data in metallic, roughness order.
    vec2 mr = texture(uMetallicRoughnessMap, surfaceUV).bg * material.surface.xy;

    mr = clamp(mr, vec2(0.0, 0.05), vec2(1.0));

    float ao = mix(1.0, texture(uOcclusionMap, surfaceUV).r, material.emissive.w);
    
    vec3 indirect = vec3(0.0);
    if (lighting.ambient.w < 0.0) {
        indirect = (1.0 - mr.x) * baseColor * lighting.ambient.rgb;
    }

    if (dot(normal, normal) > 0.0 && dot(observer, observer) > 0.0) {
        float nv = clamp(dot(normal, observer), 0.0, 1.0);
        vec3 f0 = mix(vec3(0.04), baseColor, mr.x);
        if (lighting.ambient.w > 0.0) {
            vec3 F = f0 + (max(vec3(1.0 - mr.y), f0) - f0)
                          * pow(1.0 - nv, 5.0);
            vec3 kD = (1.0 - F) * (1.0 - mr.x);
            vec3 irradiance = textureLod(uIrradianceMap, normal, 0.0).rgb;
            indirect += kD * baseColor * irradiance * lighting.ambient.w;
        }

        if (lighting.countAndReserved.z != 0) {
            vec3 R = reflect(-observer, normal);
            vec3 radiance = textureLod(uPrefilterMap, R, mr.y * 4.0).rgb;
            vec2 ab = textureLod(uBrdfLut, vec2(nv, mr.y), 0.0).rg;
            indirect += radiance * (f0 * ab.x + ab.y);
        }
    }

    vec3 appearance = indirect * ao
        + material.emissive.rgb * texture(uEmissiveMap, surfaceUV).rgb;

    int count = clamp(lighting.countAndReserved.x, 0, MaxLights);
    int shadowLightIndex = lighting.countAndReserved.y;

    for (int i = 0; i < count; ++i) {
        LightRecord source = lighting.lights[i];

        vec3 contribution = evaluateLight(source, surfacePosition, normal, observer, baseColor, mr);

        if (i == shadowLightIndex && source.typeAndReserved.x == DirectionalKind) {
            contribution *= shadowVisibility(surfacePosition, normal, -source.rayDirection.xyz);
        }

        appearance += contribution;
    }

#ifdef ALPHA_TEST
    alpha = maskCoverage(alpha);
#endif
    fragmentColor = vec4(appearance, alpha);
}