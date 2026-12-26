#version 330 core

layout(std140) uniform MaterialData {
    vec4 baseColor;
    vec4 emissive;
    vec4 surface;
} material;

uniform sampler2D uBaseColorMap;
uniform sampler2D uEmissiveMap;

in vec2 surfaceUV;

out vec4 fragmentColor;

void main() {
    vec4 sampledColor = texture(uBaseColorMap, surfaceUV);

    vec3 appearance =
        sampledColor.rgb * material.baseColor.rgb
        + material.emissive.rgb * texture(uEmissiveMap, surfaceUV).rgb;

    float alpha = sampledColor.a * material.baseColor.a;

    fragmentColor = vec4(appearance, alpha);
}