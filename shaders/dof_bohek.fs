#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D dofCoC;
uniform sampler2D gSceneColor;


const int numRing = 3;
const int pointsOnFirstRing = 3;
const float maxBlurRadius = 10;

const float PI = 3.14159265359;

void main()
{
    float coc = texture(dofCoC, TexCoords).r;
    if( coc < 0.05 )
    {
        FragColor = vec4(texture(gSceneColor, TexCoords).rgb, 1.0);
        return;
    }

    vec2 texelSize = 1.0 / vec2(textureSize(gSceneColor, 0));
    vec3 color = vec3(0.0f);
    int sampleCount = 0;
    for( int r = 1; r < numRing; r++)
    {
        int pointOnRing = pointsOnFirstRing * r;
        for( int p = 0; p < pointOnRing; p++)
        {
            float angle = ( float(p) / float(pointOnRing) ) * 2 * PI;
            vec2 offset = vec2(cos(angle), sin(angle)) * r * texelSize * coc * maxBlurRadius;
            color += texture(gSceneColor, TexCoords + offset).rgb;
        }
        sampleCount += pointOnRing;
    }

    color /= sampleCount;

    vec3 sharpColor = texture(gSceneColor, TexCoords).rgb;
    FragColor = vec4(mix(sharpColor, color, coc), 1.0);
}