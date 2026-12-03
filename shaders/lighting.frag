#version 330 core

out vec4 FragColor;

uniform vec3 uObjectColor;
uniform vec3 uLightColor;

void main()
{
    vec3 result = uLightColor * uObjectColor;

    FragColor = vec4(result, 1.0);
}
