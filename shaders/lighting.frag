#version 330 core

in vec3 fragPos;
in vec3 normal;
in vec2 texCoord;   // interpolated UV from the vertex shader

out vec4 FragColor;

struct Material {
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float shininess;
};

struct Material {
    sampler2D diffuse;    // colour map, also used for ambient
    sampler2D specular;   // highlight-intensity map (black = matte)
    float shininess;
};

struct Light {
    vec3 position;

    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
};

uniform Material uMaterial;
uniform Light uLight;
uniform vec3 uViewPos;

void main()
{
    vec3 norm = normalize(normal);
    vec3 lightDir = normalize(uLight.position - fragPos);

    // sample each map once and reuse the result
    vec3 diffuseColor  = vec3(texture(uMaterial.diffuse,  texCoord));
    vec3 specularColor = vec3(texture(uMaterial.specular, texCoord));

    // Ambient: the same map as diffuse, just at the light's (low) ambient strength
    vec3 ambient = uLight.ambient * diffuseColor;

    // Diffuse
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = uLight.diffuse * diff * diffuseColor;

    // Specular
    vec3 viewDir = normalize(uViewPos - fragPos);
    vec3 reflectDir = reflect(-lightDir, norm);

    float spec = 0.0;

    if (diff > 0.0)
    {
        spec = pow(max(dot(viewDir, reflectDir), 0.0), uMaterial.shininess);
    }

    // Specular: the map decides where the highlight is visible
    vec3 specular = uLight.specular * spec * specularColor;

    FragColor = vec4(ambient + diffuse + specular, 1.0);
}