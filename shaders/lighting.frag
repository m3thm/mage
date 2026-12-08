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

uniform Material uMaterial;
uniform Light uLight;
uniform vec3 uViewPos;


// Calculate distance-based light falloff.
float calculateAttenuation(float d)
{
    return 1.0 / (
        uLight.constant +
        uLight.linear * d +
        uLight.quadratic * d * d
    );
}


// Calculate angular spotlight falloff.
float calculateSpotIntensity(vec3 lightDir)
{
    float theta = dot(
        lightDir,
        normalize(-uLight.direction)
    );

    float epsilon =
        uLight.cutOff - uLight.outerCutOff;

    return clamp(
        (theta - uLight.outerCutOff) / epsilon,
        0.0,
        1.0
    );
}


void main()
{
    vec3 norm = normalize(normal);

    vec3 viewDir = normalize(uViewPos - fragPos);

    // Sample our material maps once.
    vec3 diffuseColor =
        vec3(texture(uMaterial.diffuse, texCoord));

    vec3 specularColor =
        vec3(texture(uMaterial.specular, texCoord));


    // Determine how light reaches the fragment.
    vec3 lightDir;

    float attenuation = 1.0;
    float intensity = 1.0;

    if (uLight.type == LIGHT_DIRECTIONAL)
    {
        lightDir = normalize(-uLight.direction);
    }
    else
    {
        vec3 toLight = uLight.position - fragPos;
        float d = length(toLight);

        // Avoid dividing by zero at the light position.
        lightDir = toLight / max(d, 0.0001);

        attenuation = calculateAttenuation(d);

        if (uLight.type == LIGHT_SPOT)
        {
            intensity = calculateSpotIntensity(lightDir);
        }
    }


    // Ambient
    vec3 ambient = uLight.ambient * diffuseColor;


    // Diffuse
    float diff = max(dot(norm, lightDir), 0.0);

    vec3 diffuse =
        uLight.diffuse * diff * diffuseColor;


    // Specular
    vec3 reflectDir = reflect(-lightDir, norm);

    float spec = 0.0;

    if (diff > 0.0)
    {
        spec = pow(
            max(dot(viewDir, reflectDir), 0.0),
            uMaterial.shininess
        );
    }

    vec3 specular =
        uLight.specular * spec * specularColor;


    // Angular falloff applies to direct illumination.
    diffuse *= intensity;
    specular *= intensity;

    // Distance falloff applies to the entire light.
    vec3 result =
        (ambient + diffuse + specular) * attenuation;

    FragColor = vec4(result, 1.0);
}