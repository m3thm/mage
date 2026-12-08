#version 330 core

in vec3 fragPos;
in vec3 normal;
in vec2 texCoord;

out vec4 FragColor;

const int LIGHT_DIRECTIONAL = 0;
const int LIGHT_POINT = 1;
const int LIGHT_SPOT = 2;

struct Material {
    sampler2D diffuse;
    sampler2D specular;
    float shininess;
};

struct Light {
    vec3 position;
    vec3 direction;

    vec3 ambient;
    vec3 diffuse;
    vec3 specular;

    int type;

    float constant;
    float linear;
    float quadratic;

    float cutOff;
    float outerCutOff;
};

const int MAX_LIGHTS = 8;

uniform Material uMaterial;
uniform Light uLights[MAX_LIGHTS];
uniform int uLightCount;
uniform vec3 uViewPos;


// Calculate distance-based light falloff.
float calculateAttenuation(Light light, float d)
{
    return 1.0 / (
        light.constant +
        light.linear * d +
        light.quadratic * d * d
    );
}


// Calculate angular spotlight falloff.
float calculateSpotIntensity(Light light, vec3 lightDir)
{
    float theta = dot(
        lightDir,
        normalize(-light.direction)
    );

    float epsilon =
        light.cutOff - light.outerCutOff;

    return clamp(
        (theta - light.outerCutOff) / epsilon,
        0.0,
        1.0
    );
}

vec3 calculateLight(Light light, vec3 norm, vec3 viewDir, vec3 diffuseColor, vec3 specularColor)
{
    vec3 lightDir;

    float attenuation = 1.0;
    float intensity = 1.0;

    // Determine how this light reaches the fragment.
    if (light.type == LIGHT_DIRECTIONAL)
    {
        lightDir = normalize(-light.direction);
    }
    else
    {
        vec3 toLight = light.position - fragPos;
        float d = length(toLight);

        lightDir = toLight / max(d, 0.0001);

        attenuation = calculateAttenuation(light, d);

        if (light.type == LIGHT_SPOT)
        {
            intensity = calculateSpotIntensity(light, lightDir);
        }
    }

    // Ambient
    vec3 ambient = light.ambient * diffuseColor;

    // Diffuse
    float diff = max(dot(norm, lightDir), 0.0);

    vec3 diffuse = light.diffuse * diff * diffuseColor;

    // Specular
    vec3 reflectDir = reflect(-lightDir, norm);

    float spec = 0.0;

    if (diff > 0.0)
    {
        spec = pow(max(dot(viewDir, reflectDir), 0.0), uMaterial.shininess);
    }

    vec3 specular = light.specular * spec * specularColor;

    // Apply angular and distance attenuation.
    diffuse *= intensity;
    specular *= intensity;

    return (ambient + diffuse + specular) * attenuation;
}

void main()
{
    vec3 norm = normalize(normal);

    vec3 viewDir = normalize(uViewPos - fragPos);

    // Sample each material map once per fragment.
    vec3 diffuseColor = vec3(texture(uMaterial.diffuse, texCoord));

    vec3 specularColor = vec3(texture(uMaterial.specular, texCoord));

    // Start with no illumination.
    vec3 result = vec3(0.0);

    // Accumulate each light's contribution.
    int count = clamp(uLightCount, 0, MAX_LIGHTS);

    for (int i = 0; i < count; ++i)
    {
        result += calculateLight(uLights[i], norm, viewDir, diffuseColor, specularColor);
    }

    FragColor = vec4(result, 1.0);
}