layout(std140) uniform MaterialData {
    vec4 baseColor;
    vec4 emissive;
    vec4 surface;
} material;

uniform sampler2D uBaseColorMap;
uniform sampler2D uEmissiveMap;
