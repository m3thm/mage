layout(std140) uniform MaterialData {
    vec4 baseColor;
    vec4 emissive;
    vec4 surface;
} material;

uniform sampler2D uBaseColorMap;
uniform sampler2D uEmissiveMap;

#ifdef ALPHA_TEST
uniform float uAlphaCutoff;
uniform bool uUseCoverage;

float maskCoverage(float alpha) {
    float width = fwidth(alpha);
    // Solid texels and single-sample rendering use glTF's exact comparison.
    if (!uUseCoverage || width < 0.00001 || alpha <= 0.0 || alpha >= 1.0 ||
        uAlphaCutoff <= 0.0 || uAlphaCutoff >= material.baseColor.a) {
        if (alpha < uAlphaCutoff) discard;
        return 1.0;
    }
    float coverage = clamp(0.5 + (alpha - uAlphaCutoff) / width, 0.0, 1.0);
    if (coverage <= 0.0) discard;
    return coverage;
}
#endif
