#version 330 core

in vec3 fragPos;
in vec3 normal;

out vec4 FragColor;

uniform vec3 uObjectColor;
uniform vec3 uLightColor;

uniform vec3 uLightPos;
uniform vec3 uViewPos;

void main()
{
    // Normalize the interpolated world-space normal.
    vec3 norm = normalize(normal);

    // Direction from the fragment towards the light.
    vec3 lightDir = normalize(uLightPos - fragPos);

    // Ambient lighting
    float ambientStrength = 0.1;

    vec3 ambient = ambientStrength * uLightColor;

    // Diffuse lighting
    float diff = max(dot(norm, lightDir), 0.0);

    vec3 diffuse = diff * uLightColor;

    // Specular lighting
    float specularStrength = 0.5;
    float shininess = 32.0;

    vec3 viewDir = normalize(uViewPos - fragPos);

    vec3 reflectDir = reflect(-lightDir, norm);

    float spec = 0.0;

    // Only calculate specular lighting on illuminated surfaces.
    if (diff > 0.0)
    {
        spec = pow(
            max(dot(viewDir, reflectDir), 0.0),
            shininess
        );
    }

    vec3 specular =
        specularStrength * spec * uLightColor;

    // Combine all lighting components.
    vec3 result =
        (ambient + diffuse + specular) * uObjectColor;

    FragColor = vec4(result, 1.0);
}
