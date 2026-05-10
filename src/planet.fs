#version 330 core

out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;

uniform sampler2D texture_diffuse1;

uniform vec3 lightPos;
uniform vec3 viewPos;
uniform vec3 lightColor;
uniform bool isSun;

void main()
{
    // ambient
    float ambientStrength = 0.3;
    vec3 ambient = ambientStrength * lightColor;

    // diffuse
    vec3 norm = normalize(Normal);
    vec3 lightDir = normalize(lightPos - FragPos);

    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * lightColor;

    // texture
    vec3 textureColor = texture(texture_diffuse1, TexCoords).rgb;

    vec3 result = (ambient + diffuse) * textureColor;

    // emission untuk matahari
    if(isSun)
    {
        result += textureColor * 1.5;
    }

    FragColor = vec4(result, 1.0);
}