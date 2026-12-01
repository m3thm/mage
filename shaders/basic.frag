#version 330 core

in vec2 texCoord;

out vec4 FragColor;

uniform sampler2D uTexture1;
uniform sampler2D uTexture2;

void main()
{
    vec4 color1 = texture(uTexture1, texCoord);
    vec4 color2 = texture(uTexture2, texCoord);

    FragColor = vec4(
        mix(color1.rgb, color2.rgb, 0.2),
        1.0
    );
}