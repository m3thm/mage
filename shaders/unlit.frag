#version 330 core

#include "frame.glsl"
#include "material.glsl"

in vec3 surfacePosition;

in vec2 surfaceUV;

out vec4 fragmentColor;

void main() {
    vec4 sampledColor = texture(uBaseColorMap, surfaceUV);

    vec3 appearance =
        sampledColor.rgb * material.baseColor.rgb
        + material.emissive.rgb * texture(uEmissiveMap, surfaceUV).rgb;

    float alpha = sampledColor.a * material.baseColor.a;

#ifdef ALPHA_TEST
    alpha = maskCoverage(alpha);
#endif
    fragmentColor = vec4(applyFog(appearance, surfacePosition), alpha);
}