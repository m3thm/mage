#version 330 core

layout(std140) uniform MaterialData {
    vec4 baseColor;
    vec4 emissive;
    vec4 surface;
} material;

uniform sampler2D uBaseColorMap;

in vec2 surfaceUV;

out vec4 fragmentColor;

void main() {
    vec4 sampledColor = texture(uBaseColorMap, surfaceUV);

    vec3 appearance =
        sampledColor.rgb * material.baseColor.rgb
        + material.emissive.rgb;

    fragmentColor = vec4(appearance, 1.0);
}