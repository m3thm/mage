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

// Integrate density along the visible part of the ray. Below base height
// density is constant. Above it, density falls exponentially with world Y.
vec3 applyFog(vec3 color, vec3 position) {
    float density = frame.fogColorDensity.a;
    if (density <= 0.0) return color;
    vec3 eye = frame.eyeAndTime.xyz;
    float distanceToEye = length(position - eye);
    float start = frame.fogParams.x;
    if (distanceToEye <= start) return color;

    float falloff = frame.fogParams.z;
    float meanDensity = 1.0;
    if (falloff > 0.0) {
        float startY = mix(eye.y, position.y, start / distanceToEye);
        float low = min(startY, position.y) - frame.fogParams.y;
        float high = max(startY, position.y) - frame.fogParams.y;
        if (high > 0.0) {
            float above = max(low, 0.0);
            float span = high - above;
            float x = falloff * span;
            // Stable limit for horizontal rays and small height differences.
            float average = exp(-falloff * above) *
                (x < 0.001 ? 1.0 - 0.5 * x : (1.0 - exp(-x)) / x);
            meanDensity = low < 0.0 ? (span * average - low) / (high - low) : average;
        }
    }
    float visibility = exp(-density * (distanceToEye - start) * meanDensity);
    return mix(frame.fogColorDensity.rgb, color, visibility);
}
