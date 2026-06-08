#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D gPosition;
uniform sampler2D gNormal;
uniform sampler2D gSceneColor;
uniform sampler2D gTAARead;
uniform bool firstFrame;

uniform mat4 prevViewProjJitter;


void main()
{  
    vec3 worldPos = texture(gPosition, TexCoords).rgb;
    vec3 currN = normalize(texture(gNormal, TexCoords).rgb);

    vec4 prevClipSpace = prevViewProjJitter * vec4( worldPos, 1.0f);
    vec2 prevUV = prevClipSpace.xy / prevClipSpace.w * 0.5 + 0.5;

    vec3 prevPos = texture(gPosition, prevUV).rgb;
    vec3 prevN = normalize(texture(gNormal, prevUV).rgb);

    float posDiff = length( worldPos - prevPos );
    float normalDiff = 1.0 - dot(currN, prevN);

    vec3 currentColor = texture( gSceneColor, TexCoords).rgb;

    if( posDiff > 0.5 || normalDiff > 0.2 )
    {
        FragColor = vec4( currentColor, 1.0);
        return;
    }

    if( firstFrame || any(lessThan(prevUV, vec2(0.0f))) || any( greaterThan(prevUV, vec2(1.0))) )
    {
        FragColor = vec4( currentColor, 1.0);
        return;
    }

    vec3 prevColor = texture( gTAARead, prevUV ).rgb;

    vec2 texelSize = 1.0 / vec2(textureSize(gSceneColor, 0));

    vec3 neighborhoodMin = currentColor;
    vec3 neighborhoodMax = currentColor;
    for( int x = -1; x <= 1; x++)
    {
        for( int y = -1; y <= 1; y++)
        {
            vec3 tempColor = texture( gSceneColor, TexCoords + vec2( x, y ) * texelSize).rgb;
            neighborhoodMin = min(neighborhoodMin, tempColor);
            neighborhoodMax = max(neighborhoodMax, tempColor);
        }
    }

    prevColor = clamp( prevColor, neighborhoodMin, neighborhoodMax);

    FragColor = vec4(mix(currentColor, prevColor, 0.65), 1.0);

}