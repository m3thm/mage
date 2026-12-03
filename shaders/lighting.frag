#version 330 core

in vec3 fragPos;
in vec3 normal;

out vec4 FragColor;

uniform vec3 uObjectColor;
uniform vec3 uLightColor;
uniform vec3 uLightPos;

void main()
{
    // Ambient lighting
    float ambientStrength = 0.1;
    vec3 ambient = ambientStrength * uLightColor;

    // Diffuse lighting
    vec3 norm = normalize(normal);
    vec3 lightDir = normalize(uLightPos - fragPos);

    float diff = max(dot(norm, lightDir), 0.0);

    vec3 diffuse = diff * uLightColor;

    // Combine lighting components.
    vec3 result = (ambient + diffuse) * uObjectColor;

    FragColor = vec4(result, 1.0);
}
