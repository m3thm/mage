#version 330 core

in vec3 fragPos;
in vec3 normal;

out vec4 FragColor;

struct Material {
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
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

    // Ambient
    vec3 ambient = uLight.ambient * uMaterial.ambient;

    // Diffuse
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = uLight.diffuse * (diff * uMaterial.diffuse);

    // Specular
    vec3 viewDir = normalize(uViewPos - fragPos);
    vec3 reflectDir = reflect(-lightDir, norm);

    float spec = 0.0;

    if (diff > 0.0)
    {
        spec = pow(max(dot(viewDir, reflectDir), 0.0), uMaterial.shininess);
    }

    vec3 specular = uLight.specular * (spec * uMaterial.specular);

    FragColor = vec4(ambient + diffuse + specular, 1.0);
}